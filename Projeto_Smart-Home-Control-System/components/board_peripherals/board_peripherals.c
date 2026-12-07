

/**
 * @file board_peripherals.c
 * @brief Implementação do driver de periféricos locais da placa Franzininho WiFi LAB01 (ESP32-S2).
 *
 * Responsável pelo controle direto de hardware:
 * - Configuração de saídas digitais GPIO para os LEDs indicadores (Laranja IO33 e Azul IO21);
 * - Geração de sinais PWM via periférico LEDC para o buzzer passivo (2,5 kHz) e LED RGB (5 kHz);
 * - Conversão matemática de coordenadas de cor HSV (Hue, Saturation, Value) para ciclos PWM RGB (0..255);
 * - Aquisição analógica com média móvel de 8 amostras no ADC1 (GPIO 1) para leitura do sensor LDR.
 */

/* === Cabeçalho Próprio e Bibliotecas do ESP-IDF === */
#include "board_peripherals.h"          /**< Mapeamento de pinos e protótipos públicos deste componente */
#include <freertos/FreeRTOS.h>          /**< Tipos fundamentais do sistema operacional em tempo real */
#include <freertos/task.h>              /**< Função vTaskDelay() usada na temporização do bipe do buzzer */
#include <driver/gpio.h>                /**< Driver de controle digital dos pinos de entrada/saída (GPIO) */
#include <driver/ledc.h>                /**< Driver de controle PWM por hardware (LED Controller - LEDC) */
#include <esp_adc/adc_oneshot.h>        /**< Driver moderno (IDF v5.x) de leitura analógica sob demanda (ADC One-Shot) */
#include <esp_log.h>                    /**< Sistema de registro de mensagens no console serial */

/* Tag de identificação deste módulo nos logs do sistema */
static const char *TAG = "board_periph";

/* Handle estático da unidade ADC1 utilizada para ler a tensão do sensor LDR */
static adc_oneshot_unit_handle_t s_adc1_handle = NULL;

/* === Atribuição dos Canais PWM (Periférico LEDC do ESP32-S2) === */
#define CH_BUZZER       LEDC_CHANNEL_0  /**< Canal 0: Acionamento sonoro do buzzer passivo (pino IO17) */
#define CH_RGB_BLUE     LEDC_CHANNEL_1  /**< Canal 1: Intensidade do LED Azul do RGB (pino IO12) */
#define CH_RGB_GREEN    LEDC_CHANNEL_2  /**< Canal 2: Intensidade do LED Verde do RGB (pino IO13) */
#define CH_RGB_RED      LEDC_CHANNEL_3  /**< Canal 3: Intensidade do LED Vermelho do RGB (pino IO14) */

/* Sub-rotina interna para converter coordenadas do espaço de cores HSV para RGB (8 bits).
 * Notas: O aplicativo RainMaker envia cores no formato HSV (Matiz, Saturação, Brilho),
 *        enquanto o LED RGB físico exige três sinais PWM individuais (Vermelho, Verde e Azul).
 *        h = Matiz (0 a 359°); s = Saturação (0 a 100%); v = Brilho/Valor (0 a 100%);
 *        r, g, b = ponteiros de saída que recebem valores de 0 a 255.
 */
static void hsv_to_rgb(int h, int s, int v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    /* Normaliza os parâmetros de entrada para escalas de ponto flutuante */
    float hf = (h % 360) / 60.0f;   /* Divide o círculo cromático (360°) em 6 setores de 60° */
    float sf = s / 100.0f;          /* Saturação normalizada entre 0.0 e 1.0 */
    float vf = v / 100.0f;          /* Brilho normalizado entre 0.0 e 1.0 */

    /* Calcula o setor dominante (0 a 5) e os componentes intermediários de interpolação */
    int i   = (int)hf;
    float f = hf - i;
    float p = vf * (1.0f - sf);
    float q = vf * (1.0f - sf * f);
    float t = vf * (1.0f - sf * (1.0f - f));

    /* Seleciona a combinação proporcional de R, G e B conforme o setor do espectro de cores */
    float rf = 0, gf = 0, bf = 0;
    switch (i) {
        case 0:  rf = vf; gf = t;  bf = p;  break; /* Vermelho -> Amarelo */
        case 1:  rf = q;  gf = vf; bf = p;  break; /* Amarelo -> Verde */
        case 2:  rf = p;  gf = vf; bf = t;  break; /* Verde -> Ciano */
        case 3:  rf = p;  gf = q;  bf = vf; break; /* Ciano -> Azul */
        case 4:  rf = t;  gf = p;  bf = vf; break; /* Azul -> Magenta */
        default: rf = vf; gf = p;  bf = q;  break; /* Magenta -> Vermelho */
    }

    /* Converte as proporções (0.0 a 1.0) para a resolução PWM de 8 bits (0 a 255) */
    *r = (uint8_t)(rf * 255);
    *g = (uint8_t)(gf * 255);
    *b = (uint8_t)(bf * 255);
}

/* Sub-rotina principal de inicialização de todo o hardware da placa.
 * Retorno: ESP_OK caso todos os GPIOs, timers PWM e canal ADC sejam configurados com êxito.
 */
esp_err_t board_peripherals_init(void)
{
    /* 1. Configuração dos LEDs Indicadores Digitais (Pino 33 = Laranja, Pino 21 = Azul) */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_LED_HOT_ORANGE) | (1ULL << PIN_LED_OK_BLUE),
        .mode         = GPIO_MODE_OUTPUT,         /* Configura ambos os pinos como saída digital */
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    /* Estado inicial: LED Laranja apagado e LED Azul aceso (assumindo ambiente < 27 °C no boot) */
    gpio_set_level(PIN_LED_HOT_ORANGE, 0);
    gpio_set_level(PIN_LED_OK_BLUE, 1);

    /* 2. Configuração do Timer PWM 0 para o Buzzer Passivo (Frequência = 2,5 kHz, Resolução = 10 bits) */
    ledc_timer_config_t buzzer_timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,   /* Escala de duty cycle de 0 a 1023 */
        .timer_num       = LEDC_TIMER_0,
        .freq_hz         = 2500,                /* Frequência audível de ressonância típica de buzzers passivos */
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&buzzer_timer));

    /* Vincula o Timer 0 ao pino físico do buzzer (IO17) inicialmente silenciado (duty = 0) */
    ledc_channel_config_t buzzer_ch = {
        .gpio_num   = PIN_BUZZER,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = CH_BUZZER,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = LEDC_TIMER_0,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&buzzer_ch));

    /* 3. Configuração do Timer PWM 1 para o LED RGB Discreto (Frequência = 5 kHz, Resolução = 8 bits)
     * A frequência de 5 kHz elimina qualquer cintilação (flicker) perceptível ao olho humano.
     */
    ledc_timer_config_t rgb_timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,    /* Escala de duty cycle de 0 a 255 por cor */
        .timer_num       = LEDC_TIMER_1,
        .freq_hz         = 5000,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&rgb_timer));

    /* Associa os três pinos do LED RGB (IO12, IO13, IO14) aos respectivos canais LEDC usando o Timer 1 */
    const int rgb_pins[3] = {PIN_RGB_BLUE, PIN_RGB_GREEN, PIN_RGB_RED};
    const ledc_channel_t rgb_chs[3] = {CH_RGB_BLUE, CH_RGB_GREEN, CH_RGB_RED};

    for (int i = 0; i < 3; i++) {
        ledc_channel_config_t ch_cfg = {
            .gpio_num   = rgb_pins[i],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel    = rgb_chs[i],
            .intr_type  = LEDC_INTR_DISABLE,
            .timer_sel  = LEDC_TIMER_1,
            .duty       = 0,                    /* Inicia com todos os canais apagados */
            .hpoint     = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
    }

    /* 4. Configuração da Unidade ADC1 e Canal 0 (GPIO 1) para leitura do Sensor LDR */
    adc_oneshot_unit_init_cfg_t init_config1 = {
        .unit_id = ADC_UNIT_1,                  /* No ESP32-S2, o GPIO 1 corresponde ao ADC1_CHANNEL_0 */
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &s_adc1_handle));

    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,       /* Resolução nativa de 13 bits no ESP32-S2 (0 a 8191) */
        .atten    = ADC_ATTEN_DB_12,            /* Atenuação de 12 dB para medir toda a faixa de 0 V a 3,3 V */
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc1_handle, ADC_CHANNEL_0, &config));

    ESP_LOGI(TAG, "Perifericos inicializados (RGB: IO12/13/14, LDR: IO1)");
    return ESP_OK;
}

/* Sub-rotina para aplicar valores brutos de PWM (0 a 255) diretamente nos três canais do LED RGB.
 * Notas: Configurada para LED RGB Cátodo Comum (0 = apagado, 255 = brilho máximo).
 *        Caso utilize um LED Ânodo Comum, basta inverter os valores usando (255 - valor).
 */
void board_rgb_set_raw(uint8_t r, uint8_t g, uint8_t b)
{
    /* Atualiza o ciclo de trabalho do canal Vermelho (IO14) */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_RGB_RED, r);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_RGB_RED);

    /* Atualiza o ciclo de trabalho do canal Verde (IO13) */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_RGB_GREEN, g);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_RGB_GREEN);

    /* Atualiza o ciclo de trabalho do canal Azul (IO12) */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_RGB_BLUE, b);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_RGB_BLUE);
}

/* Sub-rotina para acionar o LED RGB a partir de parâmetros HSV (usados pelo app RainMaker e botões).
 * Notas: Se power for false, apaga imediatamente os 3 canais; caso contrário, converte HSV em RGB.
 */
void board_rgb_set_hsv(bool power, int hue, int saturation, int brightness)
{
    if (!power) {
        board_rgb_set_raw(0, 0, 0);
        return;
    }
    uint8_t r, g, b;
    hsv_to_rgb(hue, saturation, brightness, &r, &g, &b);
    board_rgb_set_raw(r, g, b);
}

/* Sub-rotina para emitir um bipe sonoro temporizado no buzzer passivo (IO17).
 * Notas: Aplica duty cycle de 50% (512 em 10 bits) para máxima potência sonora da onda quadrada,
 *        aguarda o tempo especificado e desliga o sinal PWM.
 */
void board_buzzer_beep(int duration_ms)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER, 512);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER);

    vTaskDelay(pdMS_TO_TICKS(duration_ms));

    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER);
}

/* Sub-rotina para acender ou apagar o LED Laranja indicador de calor (GPIO 33). */
void board_set_hot_led(bool on)
{
    gpio_set_level(PIN_LED_HOT_ORANGE, on ? 1 : 0);
}

/* Sub-rotina para acender ou apagar o LED Azul indicador de temperatura adequada (GPIO 21). */
void board_set_ok_blue_led(bool on)
{
    gpio_set_level(PIN_LED_OK_BLUE, on ? 1 : 0);
}

/* Sub-rotina para ler a luminosidade ambiente do sensor LDR (GPIO 1) e retornar em porcentagem.
 * Notas: Realiza 8 leituras consecutivas e calcula a média aritmética para filtrar ruídos elétricos,
 *        convertendo o valor digital de 13 bits (0 a 8191) para a escala de 0.0% a 100.0%.
 * Retorno: Percentual de luminosidade ambiente (0.0% a 100.0%).
 */
float board_ldr_read_percent(void)
{
    /* Retorna 100% por segurança caso o ADC ainda não tenha sido inicializado */
    if (!s_adc1_handle) return 100.0f;

    /* Coleta e soma 8 amostras consecutivas do canal analógico ADC1_CHANNEL_0 */
    int raw_sum = 0;
    const int samples = 8;
    for (int i = 0; i < samples; i++) {
        int raw = 0;
        if (adc_oneshot_read(s_adc1_handle, ADC_CHANNEL_0, &raw) == ESP_OK) {
            raw_sum += raw;
        }
    }
    float avg_raw = (float)raw_sum / samples;

    /* Converte a média para porcentagem considerando a resolução de 13 bits (8191 = 3,3 V).
     * Observação de hardware:
     * - Divisor com LDR ligado ao 3,3 V (mais luz = maior tensão): mantém o cálculo direto.
     * - Divisor com LDR ligado ao GND (mais luz = menor tensão): inverter usando (100.0f - pct).
     */
    float pct = (avg_raw / 8191.0f) * 100.0f;
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    return pct;
}

/* Sub-rotina para ligar ou desligar continuamente o som do buzzer passivo sem bloquear a tarefa.
 * Notas: on = true ativa a onda quadrada de 2,5 kHz (duty 512/1023); on = false silencia (duty 0).
 */
void board_buzzer_set(bool on)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER, on ? 512 : 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, CH_BUZZER);
}
