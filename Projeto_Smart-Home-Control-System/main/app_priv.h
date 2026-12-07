/**
 * @file app_priv.h
 * @brief Cabeçalho privado compartilhado entre os módulos principais da aplicação (app_main.c e app_driver.c).
 *
 * Responsável por:
 * - Declarar os ponteiros globais (extern) dos dispositivos virtuais registrados no ESP RainMaker;
 * - Definir as constantes padrão de estado inicial da lâmpada RGB e os limiares de automação;
 * - Expor os protótipos das sub-rotinas de controle de hardware implementadas em app_driver.c.
 */

/* Diretiva que evita inclusão múltipla deste cabeçalho durante a compilação */
#pragma once

/* === Bibliotecas Padrão e do ESP-IDF === */
#include <stdint.h>             /**< Tipos inteiros de largura fixa (uint8_t, int32_t, etc.) */
#include <stdbool.h>            /**< Tipo lógico booleano padrão (bool, true, false) */
#include <esp_err.h>            /**< Tipos e códigos padronizados de erro do ESP-IDF (esp_err_t, ESP_OK) */
#include <esp_rmaker_core.h>    /**< Definição do tipo esp_rmaker_device_t para referência aos dispositivos virtuais */

/* === Ponteiros Globais para os Dispositivos Virtuais na Nuvem ===
 * Alocados em app_main.c e referenciados via 'extern' para que app_driver.c possa
 * enviar atualizações de sensores e botões físicos diretamente para o aplicativo RainMaker.
 */
extern esp_rmaker_device_t *light_device;           /**< Dispositivo "Luz Sala" (LED RGB nos pinos IO12, IO13 e IO14) */
extern esp_rmaker_device_t *temp_sensor_device;     /**< Dispositivo "Temperatura" (Sensor DHT11 no pino IO15) */
extern esp_rmaker_device_t *humidity_sensor_device; /**< Dispositivo "Umidade" (Sensor DHT11 no pino IO15) */
extern esp_rmaker_device_t *ldr_sensor_device;      /**< Dispositivo "Luminosidade" (Sensor LDR no pino analógico IO1) */
extern esp_rmaker_device_t *ac_device;              /**< Dispositivo "Ar-Condicionado" (Chave manual, Auto Mode e Temp Limite) */
extern esp_rmaker_device_t *motion_device;          /**< Dispositivo "Presenca" (Sensor de movimento simulado pelo botão SW5) */

/* === Constantes Padrão de Inicialização e Limiares de Automação === */
#define DEFAULT_LIGHT_POWER       false   /**< Estado inicial da lâmpada RGB ao ligar a placa (desligada) */
#define DEFAULT_LIGHT_BRIGHTNESS  80      /**< Brilho percentual inicial da lâmpada RGB (80%) */
#define DEFAULT_LIGHT_HUE         30      /**< Matiz inicial da cor no espaço HSV (30° = tom quente/âmbar) */
#define DEFAULT_LIGHT_SATURATION  100     /**< Saturação inicial da cor no espaço HSV (100% = cor pura) */
#define DEFAULT_TEMP_THRESHOLD    27.0f   /**< Limite térmico em °C: > 27°C liga LED Laranja (IO33); < 27°C liga LED Azul (IO21) */
#define LDR_LOW_THRESHOLD_PCT     5.0f    /**< Limite mínimo de luminosidade (5%): abaixo disso acende RGB no máximo e emite 5 bipes */

/* === Protótipos das Sub-rotinas de Controle de Hardware (Implementadas em app_driver.c) === */

/**
 * @brief Inicializa os periféricos da placa (PWM, ADC, GPIO), botões físicos, OLED e tarefa de sensores.
 */
void app_driver_init(void);

/**
 * @brief Liga ou desliga o LED RGB mantendo a cor e o brilho configurados.
 * @param power true para ligar, false para desligar.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_power(bool power);

/**
 * @brief Ajusta o nível de brilho percentual do LED RGB (0% a 100%).
 * @param brightness Novo valor de brilho.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_brightness(int brightness);

/**
 * @brief Ajusta a matiz (cor) do LED RGB no modelo HSV (0 a 359 graus).
 * @param hue Novo ângulo de matiz.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_hue(int hue);

/**
 * @brief Ajusta a saturação da cor do LED RGB no modelo HSV (0% a 100%).
 * @param saturation Novo valor de saturação.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_light_set_saturation(int saturation);

/**
 * @brief Atualiza o estado de acionamento do ar-condicionado simulado.
 * @param power true para ligado, false para desligado.
 * @return ESP_OK em caso de sucesso.
 */
esp_err_t app_ac_set_power(bool power);

/**
 * @brief Habilita ou desabilita o modo de automação local (presença e climatização).
 * @param enabled true para modo automático, false para manual.
 */
void app_set_auto_mode(bool enabled);

/**
 * @brief Atualiza a temperatura limite usada pela regra de acionamento térmico.
 * @param threshold Nova temperatura de referência em graus Celsius (°C).
 */
void app_set_temp_threshold(float threshold);
