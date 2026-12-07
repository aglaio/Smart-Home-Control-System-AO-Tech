/**
 * @file app_main.c
 * @brief Ponto de entrada principal (app_main) do sistema Casa Inteligente com ESP RainMaker.
 *
 * Responsável por:
 * - Inicializar a memória não volátil (NVS) e a pilha de rede Wi-Fi/BLE;
 * - Criar o nó principal ("Casa Inteligente LAB01") no ecossistema ESP RainMaker;
 * - Registrar os 6 dispositivos virtuais exibidos no aplicativo móvel:
 *   1. Luz Sala (Lâmpada RGB com controle de Power, Brightness, Hue e Saturation);
 *   2. Temperatura (Leitura do DHT11);
 *   3. Umidade (Leitura do DHT11);
 *   4. Luminosidade (Leitura percentual do LDR no pino IO1);
 *   5. Ar-Condicionado (Interruptor virtual + chave Auto Mode + slider Temp Limite);
 *   6. Presenca (Sensor de movimento acionado pelo botão SW5);
 * - Habilitar serviços de nuvem (OTA, fuso horário, agendamentos, cenas e Insights);
 * - Iniciar o driver de hardware local (app_driver_init) e o provisionamento de rede.
 */

/* === Bibliotecas Padrão C === */
#include <string.h>                     /**< Comparação de strings (strcmp) para identificar dispositivos e parâmetros */
#include <inttypes.h>                   /**< Macros portáveis para formatação de tipos inteiros */

/* === Sistema Operacional em Tempo Real (FreeRTOS) === */
#include <freertos/FreeRTOS.h>          /**< Definições fundamentais do núcleo FreeRTOS */
#include <freertos/task.h>              /**< Controle de tarefas e temporização (vTaskDelay) */

/* === Infraestrutura Básica do ESP-IDF === */
#include <esp_log.h>                    /**< Sistema de logging serial (ESP_LOGI, ESP_LOGE) */
#include <esp_event.h>                  /**< Loop de eventos do sistema para escutar eventos de rede/provisionamento */
#include <nvs_flash.h>                  /**< Armazenamento não volátil (NVS) para credenciais Wi-Fi e certificados */

/* === Bibliotecas do Framework IoT ESP RainMaker === */
#include <esp_rmaker_core.h>            /**< Núcleo do RainMaker: criação de nó, dispositivos, parâmetros e relatórios */
#include <esp_rmaker_standard_types.h>  /**< Tipos padronizados de dispositivos e parâmetros ("esp.device.*", "esp.param.*") */
#include <esp_rmaker_standard_params.h> /**< Construtores de parâmetros padrão (Power, Brightness, Hue, Saturation, etc.) */
#include <esp_rmaker_standard_devices.h>/**< Construtores de dispositivos padrão (Lightbulb, Temp Sensor, Switch) */
#include <esp_rmaker_schedule.h>        /**< Suporte a agendamentos horários pelo aplicativo */
#include <esp_rmaker_scenes.h>          /**< Suporte a cenas personalizadas pelo aplicativo */
#include <esp_rmaker_console.h>         /**< Comandos de diagnóstico via console serial UART/USB */
#include <esp_rmaker_ota.h>             /**< Atualização de firmware remota Over-The-Air (OTA) */
#include <esp_rmaker_common_events.h>   /**< Eventos internos comuns do ciclo de vida do RainMaker */

/* === Utilitários de Rede e Telemetria dos Exemplos RainMaker === */
#include <app_network.h>                /**< Gerenciamento de conexão Wi-Fi e provisionamento via BLE/SoftAP + QR Code */
#include <app_insights.h>               /**< Envio de diagnósticos, métricas e falhas para o painel ESP Insights */

/* === Cabeçalho Interno da Aplicação === */
#include "app_priv.h"                   /**< Protótipos das funções de controle de hardware e constantes do projeto */

/* Tag de identificação deste módulo nos logs do monitor serial */
static const char *TAG = "app_main";

/* === Ponteiros Globais para os Dispositivos Virtuais na Nuvem ===
 * Declarados como globais (extern em app_priv.h) para que o app_driver.c possa
 * atualizar seus valores sempre que houver mudança nos sensores ou botões físicos.
 */
esp_rmaker_device_t *light_device           = NULL; /**< Dispositivo "Luz Sala" (LED RGB IO12/13/14) */
esp_rmaker_device_t *temp_sensor_device     = NULL; /**< Dispositivo "Temperatura" (DHT11 IO15) */
esp_rmaker_device_t *humidity_sensor_device = NULL; /**< Dispositivo "Umidade" (DHT11 IO15) */
esp_rmaker_device_t *ldr_sensor_device      = NULL; /**< Dispositivo "Luminosidade" (LDR IO1) */
esp_rmaker_device_t *ac_device              = NULL; /**< Dispositivo "Ar-Condicionado" */
esp_rmaker_device_t *motion_device          = NULL; /**< Dispositivo "Presenca" (Botão SW5) */

/* Sub-rotina de callback executada automaticamente pelo RainMaker sempre que o usuário
 * altera algum controle no aplicativo de celular (ou via Google Assistant / Alexa).
 * Notas: device    = ponteiro para o dispositivo virtual acionado;
 *        param     = ponteiro para o parâmetro modificado;
 *        val       = novo valor enviado pela nuvem (booleano, inteiro ou float);
 *        priv_data = dados privados opcionais (não utilizado);
 *        ctx       = contexto de origem da escrita (app, agenda, cena, etc.).
 * Retorno: ESP_OK após aplicar o comando no hardware e confirmar o novo estado.
 */
static esp_err_t write_cb(const esp_rmaker_device_t *device, const esp_rmaker_param_t *param,
                          const esp_rmaker_param_val_t val, void *priv_data, esp_rmaker_write_ctx_t *ctx)
{
    /* Obtém os nomes do dispositivo e do parâmetro que geraram o evento */
    const char *device_name = esp_rmaker_device_get_name(device);
    const char *param_name  = esp_rmaker_param_get_name(param);

    /* 1. Comandos direcionados à iluminação RGB ("Luz Sala") */
    if (strcmp(device_name, "Luz Sala") == 0) {
        if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) == 0) {
            app_light_set_power(val.val.b);         /* Liga ou desliga o LED RGB */
        } else if (strcmp(param_name, ESP_RMAKER_DEF_BRIGHTNESS_NAME) == 0) {
            app_light_set_brightness(val.val.i);    /* Ajusta o brilho (0 a 100%) */
        } else if (strcmp(param_name, ESP_RMAKER_DEF_HUE_NAME) == 0) {
            app_light_set_hue(val.val.i);           /* Ajusta a cor/matiz (0 a 359°) */
        } else if (strcmp(param_name, ESP_RMAKER_DEF_SATURATION_NAME) == 0) {
            app_light_set_saturation(val.val.i);    /* Ajusta a saturação (0 a 100%) */
        }
    }
    /* 2. Comandos direcionados à climatização ("Ar-Condicionado") */
    else if (strcmp(device_name, "Ar-Condicionado") == 0) {
        if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) == 0) {
            app_ac_set_power(val.val.b);            /* Liga ou desliga o AC manualmente */
        } else if (strcmp(param_name, "Auto Mode") == 0) {
            app_set_auto_mode(val.val.b);           /* Ativa ou desativa automação local */
        } else if (strcmp(param_name, "Temp Limite") == 0) {
            app_set_temp_threshold(val.val.f);      /* Atualiza a temperatura de disparo (°C) */
        }
    }

    /* Confirma e reporta o novo valor de volta para a nuvem RainMaker */
    esp_rmaker_param_update(param, val);
    return ESP_OK;
}

/* Sub-rotina de tratamento de eventos de rede e provisionamento Wi-Fi.
 * Notas: Captura a string de payload do QR Code quando o dispositivo entra em modo de pareamento.
 */
static void event_handler(void *arg, esp_event_base_t event_base,
                          int32_t event_id, void *event_data)
{
    if (event_base == APP_NETWORK_EVENT && event_id == APP_NETWORK_EVENT_QR_DISPLAY) {
        ESP_LOGI(TAG, "Provisioning QR : %s", (char *)event_data);
    }
}

/* Função principal de inicialização do firmware (executada pelo ESP-IDF após o boot). */
void app_main(void)
{
    /* === Etapa 1: Inicialização da Memória Flash Não Volátil (NVS) ===
     * Necessária para salvar credenciais de Wi-Fi, chaves MQTT e estado do dispositivo.
     * Caso a partição esteja cheia ou em formato antigo, ela é apagada e reinicializada.
     */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* === Etapa 2: Inicialização da Camada de Rede e Eventos === */
    app_network_init();
    ESP_ERROR_CHECK(esp_event_handler_register(APP_NETWORK_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL));

    /* === Etapa 3: Criação do Nó Principal no ESP RainMaker ===
     * Habilita sincronização automática de relógio via NTP (necessária para agendamentos)
     * e define o nome comercial ("Casa Inteligente LAB01") e tipo ("Smart-Home").
     */
    esp_rmaker_config_t rainmaker_cfg = {
        .enable_time_sync = true,
    };
    esp_rmaker_node_t *node = esp_rmaker_node_init(&rainmaker_cfg, "Casa Inteligente LAB01", "Smart-Home");
    if (!node) {
        ESP_LOGE(TAG, "Falha ao inicializar node RainMaker.");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    /* === Etapa 4: Criação e Registro dos 6 Dispositivos Virtuais no Nó === */

    /* 1. Lâmpada RGB (Pinos IO12 = Azul, IO13 = Verde, IO14 = Vermelho) */
    light_device = esp_rmaker_lightbulb_device_create("Luz Sala", NULL, DEFAULT_LIGHT_POWER);
    esp_rmaker_device_add_cb(light_device, write_cb, NULL);
    esp_rmaker_device_add_param(light_device,
        esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, DEFAULT_LIGHT_BRIGHTNESS));
    esp_rmaker_device_add_param(light_device,
        esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, DEFAULT_LIGHT_HUE));
    esp_rmaker_device_add_param(light_device,
        esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, DEFAULT_LIGHT_SATURATION));
    esp_rmaker_node_add_device(node, light_device);

    /* 2. Sensor de Temperatura (Leitura do DHT11 no pino IO15) */
    temp_sensor_device = esp_rmaker_temp_sensor_device_create("Temperatura", NULL, 25.0f);
    esp_rmaker_node_add_device(node, temp_sensor_device);

    /* 3. Sensor de Umidade Relativa do Ar (Leitura do DHT11 no pino IO15) */
    humidity_sensor_device = esp_rmaker_device_create("Umidade", "esp.device.sensor", NULL);
    esp_rmaker_device_add_param(humidity_sensor_device,
        esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, "Umidade"));
    esp_rmaker_param_t *hum_param = esp_rmaker_param_create("Humidity", "esp.param.humidity",
        esp_rmaker_float(55.0f), PROP_FLAG_READ);
    esp_rmaker_device_add_param(humidity_sensor_device, hum_param);
    esp_rmaker_device_assign_primary_param(humidity_sensor_device, hum_param);
    esp_rmaker_node_add_device(node, humidity_sensor_device);

    /* 4. Sensor de Luminosidade Ambiente (Leitura analógica do LDR no pino IO1) */
    ldr_sensor_device = esp_rmaker_device_create("Luminosidade", "esp.device.sensor", NULL);
    esp_rmaker_device_add_param(ldr_sensor_device,
        esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, "Luminosidade"));
    esp_rmaker_param_t *ldr_param = esp_rmaker_param_create("Luminosidade", "esp.param.brightness",
        esp_rmaker_float(50.0f), PROP_FLAG_READ);
    esp_rmaker_device_add_param(ldr_sensor_device, ldr_param);
    esp_rmaker_device_assign_primary_param(ldr_sensor_device, ldr_param);
    esp_rmaker_node_add_device(node, ldr_sensor_device);

    /* 5. Ar-Condicionado Inteligente (Controle manual + chave Auto Mode + slider Temp Limite) */
    ac_device = esp_rmaker_switch_device_create("Ar-Condicionado", NULL, false);
    esp_rmaker_device_add_cb(ac_device, write_cb, NULL);

    /* Parâmetro customizado: Chave liga/desliga para automação local ("Auto Mode") */
    esp_rmaker_param_t *auto_param = esp_rmaker_param_create("Auto Mode", "esp.param.toggle",
        esp_rmaker_bool(true), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_param_add_ui_type(auto_param, ESP_RMAKER_UI_TOGGLE);
    esp_rmaker_device_add_param(ac_device, auto_param);

    /* Parâmetro customizado: Controle deslizante de temperatura limite (18.0°C a 38.0°C, padrão 27.0°C) */
    esp_rmaker_param_t *thresh_param = esp_rmaker_param_create("Temp Limite", "esp.param.temperature",
        esp_rmaker_float(DEFAULT_TEMP_THRESHOLD), PROP_FLAG_READ | PROP_FLAG_WRITE);
    esp_rmaker_param_add_ui_type(thresh_param, ESP_RMAKER_UI_SLIDER);
    esp_rmaker_param_add_bounds(thresh_param, esp_rmaker_float(18.0f), esp_rmaker_float(38.0f), esp_rmaker_float(0.5f));
    esp_rmaker_device_add_param(ac_device, thresh_param);
    esp_rmaker_node_add_device(node, ac_device);

    /* 6. Sensor de Presença / Movimento (Simulado pelo botão físico SW5) */
    motion_device = esp_rmaker_device_create("Presenca", "esp.device.motion-sensor", NULL);
    esp_rmaker_device_add_param(motion_device,
        esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, "Presenca"));
    esp_rmaker_param_t *motion_param = esp_rmaker_param_create("Motion", "esp.param.motion",
        esp_rmaker_bool(false), PROP_FLAG_READ);
    esp_rmaker_device_add_param(motion_device, motion_param);
    esp_rmaker_device_assign_primary_param(motion_device, motion_param);
    esp_rmaker_node_add_device(node, motion_device);

    /* === Etapa 5: Habilitação dos Serviços Complementares da Nuvem === */
    esp_rmaker_ota_enable_default();        /* Atualização remota de firmware via OTA */
    esp_rmaker_timezone_service_enable();   /* Sincronização de fuso horário local */
    esp_rmaker_schedule_enable();           /* Agendamentos de horários no app */
    esp_rmaker_scenes_enable();             /* Criação de cenas (ex.: "Modo Cinema") */
    app_insights_enable();                  /* Telemetria e diagnóstico via ESP Insights */

    /* === Etapa 6: Inicialização do Agente RainMaker, Hardware Local e Wi-Fi === */
    esp_rmaker_start();                     /* Inicia o agente RainMaker antes do hardware para evitar race conditions */
    app_driver_init();                      /* Inicializa PWM, ADC, OLED, botões físicos e tarefa de sensores */

    /* Inicia conexão Wi-Fi ou abre modo de provisionamento com Proof-of-Possession aleatório */
    err = app_network_start(POP_TYPE_RANDOM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao iniciar Wi-Fi.");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }
}