/**
 * @file oled_display.h
 * @brief Interface pública e configurações de hardware do display OLED SSD1306 (128x64) via I2C.
 *
 * Centraliza:
 * - A definição dos pinos SDA/SCL, porta I2C e velocidade de clock (400 kHz - Fast Mode);
 * - A estrutura de dados (oled_status_data_t) que transporta as leituras dos sensores e estados
 *   dos atuadores da aplicação para a camada de renderização;
 * - Os protótipos das sub-rotinas de inicialização e atualização da tela implementadas em oled_display.c.
 */

/* Garante que este cabeçalho seja incluído apenas uma vez por unidade de compilação */
#pragma once

/* === Bibliotecas Padrão e do ESP-IDF === */
#include <stdbool.h>    /**< Tipo lógico booleano padrão (bool, true, false) */
#include <esp_err.h>    /**< Tipos e códigos padronizados de retorno de erro do ESP-IDF (esp_err_t, ESP_OK) */

/* ============================================================================
 * Configurações do Barramento I2C - Franzininho WiFi LAB01 (ESP32-S2)
 * ============================================================================ */
#define OLED_I2C_SDA_PIN        8           /**< Pino GPIO 8: Linha de dados bidirecional do barramento I2C (SDA) */
#define OLED_I2C_SCL_PIN        9           /**< Pino GPIO 9: Linha de clock síncrono do barramento I2C (SCL) */
#define OLED_I2C_PORT           I2C_NUM_0   /**< Controlador periférico I2C número 0 do ESP32-S2 */
#define OLED_I2C_FREQ_HZ        400000      /**< Frequência de comunicação I2C: 400 kHz (Fast Mode) */

/* ============================================================================
 * Estrutura de Dados de Status Exibidos no Display OLED
 * ============================================================================ */

/**
 * @brief Estrutura que agrupa todas as informações ambientais e estados dos atuadores
 *        a serem renderizados simultaneamente na tela do display OLED.
 */
typedef struct {
    float temperature;      /**< Temperatura atual medida pelo sensor DHT11 em graus Celsius (°C) */
    float humidity;         /**< Umidade relativa do ar medida pelo sensor DHT11 em porcentagem (%) */
    float luminosity_pct;   /**< Luminosidade ambiente medida pelo sensor LDR no pino IO1 (0.0% a 100.0%) */
    bool  light_on;         /**< Estado atual da lâmpada RGB (true = ligada, false = desligada) */
    int   brightness;       /**< Nível de brilho percentual atual do LED RGB (0 a 100%) */
    bool  ac_on;            /**< Estado atual do ar-condicionado simulado (true = ligado, false = desligado) */
    bool  motion;           /**< Indicação de presença/movimento detectado pelo botão SW5 (true = sim, false = não) */
    bool  auto_mode;        /**< Modo de operação atual do sistema (true = Automático [AUTO], false = Manual [MAN]) */
} oled_status_data_t;

/* ============================================================================
 * Protótipos das Sub-rotinas de Controle do Display OLED
 * ============================================================================ */

/**
 * @brief Inicializa o barramento I2C mestre e configura o controlador gráfico SSD1306 (128x64 pixels),
 *        limpando a tela e exibindo a mensagem inicial de boas-vindas.
 * @return ESP_OK em caso de sucesso na inicialização do barramento e do display.
 */
esp_err_t oled_display_init(void);

/**
 * @brief Atualiza o conteúdo visual da tela OLED com os valores atuais contidos na estrutura recebida.
 * @param data Ponteiro constante para a estrutura oled_status_data_t preenchida com os dados recentes.
 */
void oled_display_update(const oled_status_data_t *data);
