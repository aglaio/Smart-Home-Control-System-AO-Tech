/**
 * @file board_peripherals.h
 * @brief Interface pública e mapeamento de hardware dos periféricos locais da placa Franzininho WiFi LAB01 (ESP32-S2).
 *
 * Centraliza:
 * - As definições dos pinos GPIO conectados ao LED RGB, sensores (LDR e DHT11), buzzer, LEDs indicadores e botões;
 * - Os protótipos das sub-rotinas de inicialização e controle de baixo nível (PWM/LEDC, ADC e GPIO)
 *   implementadas em board_peripherals.c.
 */

/* Garante que este cabeçalho seja incluído apenas uma vez por unidade de compilação */
#pragma once

/* === Bibliotecas Padrão e do ESP-IDF === */
#include <stdint.h>     /**< Tipos inteiros com tamanho fixo (ex.: uint8_t para valores PWM de 0 a 255) */
#include <stdbool.h>    /**< Tipo lógico booleano padrão (bool, true, false) */
#include <esp_err.h>    /**< Tipos e códigos de retorno de erro do ESP-IDF (esp_err_t, ESP_OK) */

/* ============================================================================
 * Mapeamento de Pinos GPIO - Franzininho WiFi LAB01 (ESP32-S2)
 * ============================================================================ */

/* --- Canais PWM do LED RGB Discreto --- */
#define PIN_RGB_BLUE            12  /**< Pino GPIO 12: Canal Azul do LED RGB (controlado via LEDC PWM) */
#define PIN_RGB_GREEN           13  /**< Pino GPIO 13: Canal Verde do LED RGB (controlado via LEDC PWM) */
#define PIN_RGB_RED             14  /**< Pino GPIO 14: Canal Vermelho do LED RGB (controlado via LEDC PWM) */

/* --- Sensores e Atuadores Ambientais --- */
#define PIN_LDR_ADC             1   /**< Pino GPIO 1: Entrada analógica do sensor LDR (ADC1_CHANNEL_0 no ESP32-S2) */
#define PIN_BUZZER              17  /**< Pino GPIO 17: Buzzer passivo para alertas sonoros (controlado via LEDC PWM) */
#define PIN_LED_HOT_ORANGE      33  /**< Pino GPIO 33: LED Laranja indicador de temperatura elevada (> 27 °C) */
#define PIN_LED_OK_BLUE         21  /**< Pino GPIO 21: LED Azul indicador de temperatura adequada (< 27 °C) */
#define PIN_DHT11               15  /**< Pino GPIO 15: Barramento digital One-Wire do sensor DHT11 (Temp/Umidade) */

/* --- Botões Físicos (Ativos em Nível Baixo com Pull-Up Interno) --- */
#define PIN_BTN_1_TOGGLE        7   /**< Pino GPIO 7 (SW1): Liga ou desliga o LED RGB */
#define PIN_BTN_2_BRIGHT_UP     5   /**< Pino GPIO 5 (SW2): Aumenta o brilho do LED RGB (+20%) */
#define PIN_BTN_3_BRIGHT_DOWN   6   /**< Pino GPIO 6 (SW3): Diminui o brilho do LED RGB (-20%) */
#define PIN_BTN_4_COLOR         4   /**< Pino GPIO 4 (SW4): Alterna entre cores predefinidas no LED RGB */
#define PIN_BTN_5_MOTION        3   /**< Pino GPIO 3 (SW5): Simula detecção de presença/movimento */
#define PIN_BTN_6_AUTO          2   /**< Pino GPIO 2 (SW6): Ativa ou desativa o modo de automação local */
#define PIN_BTN_BOOT            0   /**< Pino GPIO 0 (BOOT): Reset de credenciais Wi-Fi (3s) ou fábrica (10s) */

/* ============================================================================
 * Protótipos das Sub-rotinas de Controle de Hardware
 * ============================================================================ */

/**
 * @brief Inicializa os pinos GPIO de saída, os timers/canais PWM (LEDC) para o buzzer
 *        e LED RGB, e a unidade ADC1 para leitura do sensor LDR.
 * @return ESP_OK em caso de sucesso na configuração de todos os periféricos.
 */
esp_err_t board_peripherals_init(void);

/**
 * @brief Aciona o LED RGB convertendo coordenadas do espaço de cores HSV para RGB (PWM 8 bits).
 * @param power      true para acender o LED RGB, false para apagar todos os canais (0, 0, 0).
 * @param hue        Ângulo de matiz da cor (0 a 359 graus).
 * @param saturation Saturação da cor (0% = branco puro, 100% = cor totalmente saturada).
 * @param brightness Intensidade luminosa / brilho (0% a 100%).
 */
void board_rgb_set_hsv(bool power, int hue, int saturation, int brightness);

/**
 * @brief Define diretamente o ciclo de trabalho PWM (0 a 255) de cada canal do LED RGB.
 * @param r Intensidade do canal Vermelho (0 a 255).
 * @param g Intensidade do canal Verde (0 a 255).
 * @param b Intensidade do canal Azul (0 a 255).
 */
void board_rgb_set_raw(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Emite um sinal sonoro no buzzer passivo por um tempo determinado (chamada bloqueante).
 * @param duration_ms Duração do bipe em milissegundos.
 */
void board_buzzer_beep(int duration_ms);

/**
 * @brief Liga ou desliga o LED Laranja indicador de temperatura acima do limite.
 * @param on true para acender, false para apagar.
 */
void board_set_hot_led(bool on);

/**
 * @brief Liga ou desliga o LED Azul indicador de temperatura dentro da faixa adequada.
 * @param on true para acender, false para apagar.
 */
void board_set_ok_blue_led(bool on);

/**
 * @brief Realiza a leitura analógica (com média de amostras) do sensor LDR no pino IO1
 *        e converte o resultado para uma escala percentual de luminosidade.
 * @return Luminosidade ambiente medida de 0.0% (escuro total) a 100.0% (iluminação máxima).
 */
float board_ldr_read_percent(void);

/**
 * @brief Liga ou desliga continuamente o sinal PWM do buzzer passivo (sem bloqueio de tarefa).
 * @param on true para ativar o som contínuo, false para silenciar o buzzer.
 */
void board_buzzer_set(bool on);
