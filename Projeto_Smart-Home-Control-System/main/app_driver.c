/* Arquivo app_driver.c
 
 Camada de controle de hardware e automação local da Casa Inteligente.

 Responsável por:
 - gerenciar o estado do LED RGB (ligado/desligado, brilho, matiz e saturação);
 - tratar as interrupções/eventos dos 6 botões físicos da Franzininho WiFi LAB01;
 - executar a tarefa periódica de leitura dos sensores LDR (luminosidade) e DHT11 (temperatura/umidade);
 - aplicar as automações locais de iluminação, climatização, alertas sonoros (buzzer) e LEDs indicadores;
 - sincronizar as mudanças locais com a nuvem ESP RainMaker e com o display OLED.
*/

//## Bibliotecas.

//# Biblioteca Padrão.

#include <string.h> // funções padrão de manipulação de strings e memória.

//# Biblioteca do ESP-IDF.

#include <sdkconfig.h> // configurações geradas pelo menuconfig do projeto ESP-IDF.
#include <esp_log.h>   // sistema de registro de logs no monitor serial.

//# Biblioteca do FreeRTOS.

#include <freertos/FreeRTOS.h> // núcleo do sistema operacional em tempo real (FreeRTOS).
#include <freertos/task.h>     // gerenciamento de tarefas do FreeRTOS.

//# Drivers de Componentes Externos (Botões e Sensor DHT).

#include <iot_button.h>  // API genérica para gerenciamento de eventos de botões.
#include <button_gpio.h> // driver específico para leitura de botões conectados a pinos GPIO.
#include <dht.h>         // sensor de temperatura e umidade DHT11.

//# Framework IoT ESP RainMaker e Utilitários de Reset.

#include <esp_rmaker_core.h>            // núcleo do ESP RainMaker para comunicação e atualização de dispositivos na nuvem.
#include <esp_rmaker_standard_params.h> // nomes e tipos padronizados de parâmetros.
#include <app_reset.h>                  // utilitário para reset de credenciais Wi-Fi e reset de fábrica via botão BOOT.

//# Módulos e Componentes Próprios do Projeto.

#include "board_peripherals.h" // controle de hardware da placa (LED RGB PWM, ADC do LDR, Buzzer e LEDs).
#include "oled_display.h"      // interface de comunicação I2C e renderização de telas no display OLED SSD1306.
#include "app_priv.h"          // definições inter.

/* Tag utilizada nos logs do monitor serial para identificar mensagens deste módulo */
static const char *TAG = "app_driver";

/* Tempos (em segundos) para pressionamento longo do botão BOOT (reset de rede/fábrica) */
#define WIFI_RESET_TIMEOUT       3
#define FACTORY_RESET_TIMEOUT    10

//# Variáveis de Estado Interno da Iluminação RGB.

static bool g_light_power      = DEFAULT_LIGHT_POWER;      // Estado atual da lâmpada (true = ligada).
static int  g_light_brightness = DEFAULT_LIGHT_BRIGHTNESS; // Brilho atual (0 a 100%).
static int  g_light_hue        = DEFAULT_LIGHT_HUE;        // Matiz da cor no espaço HSV (0 a 359°).
static int  g_light_saturation = DEFAULT_LIGHT_SATURATION; // Saturação da cor no espaço HSV (0 a 100%).

//# Variáveis de Estado dos Sensores e Automações.

static bool  g_ac_power        = false;                     // Estado do ar-condicionado simulado.
static bool  g_auto_mode       = true;                      // Habilita/desabilita automações locais.
static bool  g_motion_detected = false;                     // Estado atual do sensor de presença.
static float g_temp_threshold  = DEFAULT_TEMP_THRESHOLD;    // Limite de temperatura (27.0 °C).
static float g_last_temp       = 25.0f;                     // Última temperatura lida do DHT11 (°C).
static float g_last_hum        = 55.0f;                     // Última umidade relativa lida do DHT11 (%).
static float g_last_ldr        = 50.0f;                     // Última luminosidade lida do LDR (%).

/* Sub-rotina para atualização do conteúdo exibido no display OLED com os dados mais
  recentes do sistema.
*/
static void refresh_oled(void) {

    /* Agrupa as variáveis globais atuais do sistema na estrutura esperada pelo driver do OLED */
    oled_status_data_t status = {
        .temperature    = g_last_temp,        /* Última temperatura lida do DHT11 (°C) */
        .humidity       = g_last_hum,         /* Última umidade relativa lida do DHT11 (%) */
        .luminosity_pct = g_last_ldr,         /* Última luminosidade medida pelo LDR (%) */
        .light_on       = g_light_power,      /* Estado atual da iluminação RGB (ligada/desligada) */
        .brightness     = g_light_brightness, /* Percentual atual de brilho do LED RGB (0 a 100%) */
        .ac_on          = g_ac_power,         /* Estado atual do ar-condicionado simulado */
        .motion         = g_motion_detected,  /* Indicação de presença/movimento detectado */
        .auto_mode      = g_auto_mode,        /* Modo de operação atual (Automático ou Manual) */
    };

    /* Envia a estrutura preenchida via barramento I2C para renderizar na tela do SSD1306 */
    oled_display_update(&status);
}

/* Sub-rotina que liga ou desliga o LED RGB mantendo a cor e o brilho configurados.
 * Notas: power = true para ligar, false para desligar.
 * Retorno: ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_power(bool power) {

    /* Atualiza a variável global com o novo estado de energia da lâmpada */
    g_light_power = power;

    /* Aplica o estado no hardware via PWM (LEDC), preservando matiz, saturação e brilho */
    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);

    /* Atualiza imediatamente o status "RGB: ON/OFF" exibido no display OLED */
    refresh_oled();

    return ESP_OK;
}

/**
 * @brief Ajusta o nível de brilho do LED RGB (limitado entre 0% e 100%).
 *
 * @param brightness Novo valor de brilho percentual.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_brightness(int brightness)
{
    if (brightness < 0) brightness = 0;
    if (brightness > 100) brightness = 100;
    g_light_brightness = brightness;
    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);
    refresh_oled();
    return ESP_OK;
}

/**
 * @brief Ajusta a matiz (Hue) da cor do LED RGB no modelo HSV.
 *
 * @param hue Ângulo de matiz (0 a 359 graus).
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_hue(int hue)
{
    g_light_hue = hue % 360;
    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);
    refresh_oled();
    return ESP_OK;
}

/**
 * @brief Ajusta a saturação da cor do LED RGB no modelo HSV (0% = branco, 100% = cor pura).
 *
 * @param saturation Percentual de saturação (0 a 100%).
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_saturation(int saturation)
{
    if (saturation < 0) saturation = 0;
    if (saturation > 100) saturation = 100;
    g_light_saturation = saturation;
    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);
    refresh_oled();
    return ESP_OK;
}

/**
 * @brief Atualiza o estado interno do ar-condicionado simulado e reflete no OLED.
 *
 * @param power true para ligado, false para desligado.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_ac_set_power(bool power)
{
    g_ac_power = power;
    refresh_oled();
    return ESP_OK;
}

/**
 * @brief Ativa ou desativa o modo de automação local (presença e climatização).
 *
 * @param enabled true para modo automático, false para manual.
 */
void app_set_auto_mode(bool enabled)
{
    g_auto_mode = enabled;
    refresh_oled();
}

/**
 * @brief Define a temperatura limite de acionamento térmico (ajustável pelo app).
 *
 * @param threshold Temperatura em graus Celsius (°C).
 */
void app_set_temp_threshold(float threshold)
{
    g_temp_threshold = threshold;
}

/**
 * @brief Envia todos os parâmetros atuais da lâmpada RGB (Power, Brightness, Hue, Saturation)
 *        para a nuvem ESP RainMaker, mantendo o aplicativo sincronizado com os botões físicos.
 */
static void report_light_state_to_cloud(void)
{
    if (!light_device) return;
    esp_rmaker_param_update_and_report(
        esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_POWER_NAME),
        esp_rmaker_bool(g_light_power));
    esp_rmaker_param_update_and_report(
        esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_BRIGHTNESS_NAME),
        esp_rmaker_int(g_light_brightness));
    esp_rmaker_param_update_and_report(
        esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_HUE_NAME),
        esp_rmaker_int(g_light_hue));
    esp_rmaker_param_update_and_report(
        esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_SATURATION_NAME),
        esp_rmaker_int(g_light_saturation));
}

/* ============================================================================
 * Callbacks dos 6 Botões Físicos da Franzininho WiFi LAB01
 * ============================================================================ */

/**
 * @brief Botão 1 (SW1): Alterna entre ligar e desligar o LED RGB.
 */
static void btn1_toggle_cb(void *handle, void *usr_data)
{
    app_light_set_power(!g_light_power);
    if (light_device) {
        esp_rmaker_param_update_and_report(
            esp_rmaker_device_get_param_by_name(light_device, ESP_RMAKER_DEF_POWER_NAME),
            esp_rmaker_bool(g_light_power));
    }
}

/**
 * @brief Botão 2 (SW2): Aumenta o brilho do LED RGB em passos de +20% (até 100%).
 *        Caso o LED esteja desligado, liga-o automaticamente.
 */
static void btn2_bright_up_cb(void *handle, void *usr_data)
{
    int next = (g_light_brightness + 20 > 100) ? 100 : g_light_brightness + 20;
    if (!g_light_power) g_light_power = true;
    app_light_set_brightness(next);
    report_light_state_to_cloud();
}

/**
 * @brief Botão 3 (SW3): Reduz o brilho do LED RGB em passos de -20% (mínimo de 10%).
 */
static void btn3_bright_down_cb(void *handle, void *usr_data)
{
    int next = (g_light_brightness - 20 < 10) ? 10 : g_light_brightness - 20;
    app_light_set_brightness(next);
    report_light_state_to_cloud();
}

/**
 * @brief Botão 4 (SW4): Cicla entre 5 cores predefinidas no LED RGB
 *        (Vermelho -> Verde -> Azul -> Amarelo -> Branco).
 */
static void btn4_color_cycle_cb(void *handle, void *usr_data)
{
    static const int hues[] = {0, 120, 240, 60, 0};
    static const int sats[] = {100, 100, 100, 100, 0};
    static int idx = 0;

    idx = (idx + 1) % 5;
    g_light_power      = true;
    g_light_hue        = hues[idx];
    g_light_saturation = sats[idx];

    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);
    refresh_oled();
    report_light_state_to_cloud();
}

/**
 * @brief Botão 5 (SW5 - Pressionado): Simula a detecção de presença/movimento.
 *        Envia notificação push para o celular e acende a luz se o modo automático estiver ativo.
 */
static void btn5_motion_press_cb(void *handle, void *usr_data)
{
    if (g_motion_detected) return;
    g_motion_detected = true;
    refresh_oled();

    if (motion_device) {
        esp_rmaker_param_update_and_report(
            esp_rmaker_device_get_param_by_name(motion_device, "Motion"),
            esp_rmaker_bool(true));
        esp_rmaker_raise_alert("Movimento detectado na sala!");
    }

    /* Automação de presença: acende a luz automaticamente */
    if (g_auto_mode && !g_light_power) {
        app_light_set_power(true);
        report_light_state_to_cloud();
    }
}

/**
 * @brief Botão 5 (SW5 - Solto): Informa à nuvem que o ambiente voltou a ficar sem movimento.
 */
static void btn5_motion_release_cb(void *handle, void *usr_data)
{
    if (!g_motion_detected) return;
    g_motion_detected = false;
    refresh_oled();

    if (motion_device) {
        esp_rmaker_param_update_and_report(
            esp_rmaker_device_get_param_by_name(motion_device, "Motion"),
            esp_rmaker_bool(false));
    }
}

/**
 * @brief Botão 6 (SW6): Alterna o modo automático (ON/OFF) com confirmação sonora curta.
 */
static void btn6_auto_toggle_cb(void *handle, void *usr_data)
{
    app_set_auto_mode(!g_auto_mode);
    board_buzzer_beep(80);
    if (ac_device) {
        esp_rmaker_param_update_and_report(
            esp_rmaker_device_get_param_by_name(ac_device, "Auto Mode"),
            esp_rmaker_bool(g_auto_mode));
    }
}

/* ============================================================================
 * Tarefa FreeRTOS de Monitoramento Ambiental (LDR + DHT11 + OLED)
 * ============================================================================ */

/**
 * @brief Tarefa executada em segundo plano a cada 1 segundo para ler sensores e aplicar regras:
 *        1. LDR (GPIO 1): se luminosidade < 5%, acende RGB no máximo (branco) e emite 5 bipes de 200 ms.
 *        2. DHT11 (GPIO 15): se temperatura > 27 °C, liga LED Laranja (IO33) e desliga Azul (IO21);
 *           se temperatura < 27 °C, liga LED Azul (IO21) e desliga Laranja (IO33).
 *        3. Atualiza os dados na nuvem RainMaker e na tela do display OLED.
 */
static void sensors_monitor_task(void *arg)
{
    bool hot_alert_sent    = false; /**< Evita envio repetido de alertas push de calor */
    bool ldr_low_triggered = false; /**< Trava de disparo único enquanto a luz estiver abaixo de 5% */

    while (1) {
        /* 1. Leitura analógica do sensor LDR (GPIO 1) */
        g_last_ldr = board_ldr_read_percent();
        ESP_LOGI(TAG, "Luminosidade LDR (IO1): %.1f%%", g_last_ldr);

        if (ldr_sensor_device) {
            esp_rmaker_param_update_and_report(
                esp_rmaker_device_get_param_by_name(ldr_sensor_device, "Luminosidade"),
                esp_rmaker_float(g_last_ldr));
        }

        /* Regra de baixa luminosidade (< 5%):
         * Executa apenas na transição de claro para escuro (ldr_low_triggered == false),
         * deixando o LED RGB livre logo em seguida para ajustes manuais pelos botões. */
        if (g_last_ldr < LDR_LOW_THRESHOLD_PCT) {
            if (!ldr_low_triggered) {
                ldr_low_triggered = true;
                ESP_LOGW(TAG, "Luminosidade abaixo de 5%%! Emitindo 5 bipes e acionando LED RGB no maximo.");

                /* Aciona os 3 canais do LED RGB no máximo (Branco 100%: R=255, G=255, B=255) */
                g_light_power      = true;
                g_light_hue        = 0;
                g_light_saturation = 0;
                g_light_brightness = 100;
                board_rgb_set_raw(255, 255, 255);
                refresh_oled();

                /* Emite exatamente 5 bipes de 200 ms espaçados por 200 ms e desliga o buzzer */
                for (int i = 0; i < 5; i++) {
                    board_buzzer_beep(200);
                    if (i < 4) {
                        vTaskDelay(pdMS_TO_TICKS(200));
                    }
                }
                board_buzzer_set(false);

                report_light_state_to_cloud();
                esp_rmaker_raise_alert("Baixa luminosidade (<5%): Luz acionada no maximo!");
            }
        } else if (g_last_ldr > (LDR_LOW_THRESHOLD_PCT + 3.0f)) {
            /* Histerese de 3% (acima de 8%) para evitar oscilação e rearmar o gatilho */
            ldr_low_triggered = false;
        }

        /* 2. Leitura digital do sensor DHT11 (Temperatura e Umidade) */
        float temp = 0.0f, hum = 0.0f;
        if (dht_read_float_data(DHT_TYPE_DHT11, PIN_DHT11, &hum, &temp) == ESP_OK) {
            g_last_temp = temp;
            g_last_hum  = hum;

            if (temp_sensor_device) {
                esp_rmaker_param_update_and_report(
                    esp_rmaker_device_get_param_by_name(temp_sensor_device, ESP_RMAKER_DEF_TEMPERATURE_NAME),
                    esp_rmaker_float(g_last_temp));
            }
            if (humidity_sensor_device) {
                esp_rmaker_param_update_and_report(
                    esp_rmaker_device_get_param_by_name(humidity_sensor_device, "Humidity"),
                    esp_rmaker_float(g_last_hum));
            }

            /* Regra Térmica (Limite padrão = 27.0 °C):
             * - Acima de 27 °C: LED Laranja (IO33) ON, LED Azul (IO21) OFF e liga AC automático
             * - Abaixo de 27 °C: LED Azul (IO21) ON, LED Laranja (IO33) OFF e desliga AC automático */
            if (g_last_temp > g_temp_threshold) {
                board_set_hot_led(true);      /* LED Laranja (Pino 33) ON */
                board_set_ok_blue_led(false); /* LED Azul (Pino 21) OFF */

                if (g_auto_mode && !g_ac_power) {
                    app_ac_set_power(true);
                    if (ac_device) {
                        esp_rmaker_param_update_and_report(
                            esp_rmaker_device_get_param_by_name(ac_device, ESP_RMAKER_DEF_POWER_NAME),
                            esp_rmaker_bool(true));
                    }
                }

                if (!hot_alert_sent) {
                    esp_rmaker_raise_alert("Alerta: Temperatura acima de 27C!");
                    hot_alert_sent = true;
                }
            } else if (g_last_temp < g_temp_threshold) {
                board_set_hot_led(false);     /* LED Laranja (Pino 33) OFF */
                board_set_ok_blue_led(true);  /* LED Azul (Pino 21) ON */
                hot_alert_sent = false;

                if (g_auto_mode && g_ac_power) {
                    app_ac_set_power(false);
                    if (ac_device) {
                        esp_rmaker_param_update_and_report(
                            esp_rmaker_device_get_param_by_name(ac_device, ESP_RMAKER_DEF_POWER_NAME),
                            esp_rmaker_bool(false));
                    }
                }
            }
        }

        /* 3. Atualiza as informações no display OLED */
        refresh_oled();

        /* Aguarda 1 segundo até o próximo ciclo de leitura */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/**
 * @brief Função auxiliar para configurar um botão GPIO usando a biblioteca espressif/button v4.x.
 *
 * @param gpio_num   Número do pino GPIO conectado ao botão (ativo em nível baixo com pull-up).
 * @param press_cb   Callback executado ao pressionar o botão (pode ser NULL).
 * @param release_cb Callback executado ao soltar o botão (pode ser NULL).
 */
static void register_gpio_button(int gpio_num, button_cb_t press_cb, button_cb_t release_cb)
{
    const button_config_t btn_cfg = {0};
    const button_gpio_config_t gpio_cfg = {
        .gpio_num          = gpio_num,
        .active_level      = 0,
        .enable_power_save = false,
        .disable_pull      = false, /* Habilita resistor pull-up interno */
    };

    button_handle_t btn = NULL;
    if (iot_button_new_gpio_device(&btn_cfg, &gpio_cfg, &btn) == ESP_OK && btn) {
        if (press_cb) {
            iot_button_register_cb(btn, BUTTON_PRESS_DOWN, NULL, press_cb, NULL);
        }
        if (release_cb) {
            iot_button_register_cb(btn, BUTTON_PRESS_UP, NULL, release_cb, NULL);
        }
    }
}

/**
 * @brief Inicializa todos os periféricos de hardware, botões, display OLED e a tarefa de sensores.
 */
void app_driver_init(void)
{
    /* Configura o botão BOOT (GPIO 0) para reset de Wi-Fi (3s) e reset de fábrica (10s) */
    app_reset_button_register(
        app_reset_button_create(PIN_BTN_BOOT, 0),
        WIFI_RESET_TIMEOUT,
        FACTORY_RESET_TIMEOUT
    );

    /* Inicializa PWM do LED RGB (IO12/13/14), Buzzer (IO17), LEDs indicadores e ADC do LDR (IO1) */
    ESP_ERROR_CHECK(board_peripherals_init());

    /* Inicializa o barramento I2C e a tela do display OLED SSD1306 */
    oled_display_init();

    /* Aplica o estado inicial do LED RGB */
    board_rgb_set_hsv(g_light_power, g_light_hue, g_light_saturation, g_light_brightness);

    /* Registra os 6 botões físicos da placa Franzininho WiFi LAB01 */
    register_gpio_button(PIN_BTN_1_TOGGLE,      btn1_toggle_cb, NULL);
    register_gpio_button(PIN_BTN_2_BRIGHT_UP,   btn2_bright_up_cb, NULL);
    register_gpio_button(PIN_BTN_3_BRIGHT_DOWN, btn3_bright_down_cb, NULL);
    register_gpio_button(PIN_BTN_4_COLOR,       btn4_color_cycle_cb, NULL);
    register_gpio_button(PIN_BTN_5_MOTION,      btn5_motion_press_cb, btn5_motion_release_cb);
    register_gpio_button(PIN_BTN_6_AUTO,        btn6_auto_toggle_cb, NULL);

    /* Exibe a primeira tela com os valores iniciais e inicia a tarefa de monitoramento */
    refresh_oled();
    xTaskCreate(sensors_monitor_task, "sensors_task", 4096, NULL, 5, NULL);
}