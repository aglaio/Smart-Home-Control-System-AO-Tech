/**
 * @file oled_display.c
 * @brief Implementação do driver de controle e renderização do display OLED SSD1306 (128x64 pixels) via I2C.
 *
 * Responsável por:
 * - Inicializar a interface de comunicação I2C mestre utilizando a biblioteca esp-idf-ssd1306;
 * - Configurar a resolução (128x64), limpeza inicial e contraste máximo do controlador SSD1306;
 * - Formatar e desenhar nas páginas (linhas) da tela os valores atualizados dos sensores
 *   (Temperatura, Umidade e Luminosidade LDR) e o status dos atuadores (Luz Sala, AC e Presença).
 */

/* === Cabeçalho Próprio e Bibliotecas Necessárias === */
#include "oled_display.h"   /**< Definições de pinos I2C, estrutura oled_status_data_t e protótipos públicos */
#include <stdio.h>          /**< Função snprintf() para formatação segura de strings com valores numéricos */
#include <string.h>         /**< Função strlen() para calcular o comprimento exato de cada linha exibida */
#include <esp_log.h>        /**< Sistema de registro de logs no console serial (ESP_LOGI) */
#include "ssd1306.h"        /**< Biblioteca gráfica do controlador SSD1306 (nopnop2002/esp-idf-ssd1306) */

/* Tag de identificação deste módulo nas mensagens do monitor serial */
static const char *TAG = "oled_disp";

/* Instância estática da estrutura de controle do display SSD1306 */
static SSD1306_t s_dev;

/* Flag interna que garante que nenhuma atualização seja enviada antes da inicialização do I2C */
static bool s_oled_ready = false;

/* Sub-rotina de inicialização do barramento I2C e do controlador gráfico SSD1306.
 * Notas: Configura os pinos SDA e SCL definidos em oled_display.h (sem pino de reset dedicado: -1),
 *        define resolução de 128x64 pixels, apaga o buffer de vídeo e ajusta o contraste máximo (0xFF).
 * Retorno: ESP_OK após concluir a inicialização com sucesso.
 */
esp_err_t oled_display_init(void)
{
    /* Inicializa o barramento I2C mestre nos pinos configurados (reset = -1 pois não há pino RST externo) */
    i2c_master_init(&s_dev, OLED_I2C_SDA_PIN, OLED_I2C_SCL_PIN, -1);

    /* Configura o controlador SSD1306 para a matriz de 128 colunas por 64 linhas */
    ssd1306_init(&s_dev, 128, 64);

    /* Limpa toda a memória gráfica da tela (false = fundo preto, sem inversão de cores) */
    ssd1306_clear_screen(&s_dev, false);

    /* Ajusta o brilho/contraste dos pixels OLED para o nível máximo (255 / 0xFF) */
    ssd1306_contrast(&s_dev, 0xff);

    /* Habilita a flag indicando que o display está pronto para receber dados */
    s_oled_ready = true;
    ESP_LOGI(TAG, "Display OLED SSD1306 iniciado (SDA:%d, SCL:%d)", OLED_I2C_SDA_PIN, OLED_I2C_SCL_PIN);
    return ESP_OK;
}

/* Sub-rotina de atualização completa da tela OLED com os dados ambientais e estados atuais.
 * Notas: O display 128x64 é dividido verticalmente em 8 páginas (linhas de 0 a 7) de 8 pixels de altura cada,
 *        com capacidade de até ~16 a 20 caracteres por linha na fonte padrão 8x8.
 *        data = ponteiro constante para a estrutura contendo as leituras e estados recentes.
 */
void oled_display_update(const oled_status_data_t *data)
{
    /* Aborta com segurança caso o display não esteja inicializado ou o ponteiro seja nulo */
    if (!s_oled_ready || !data) return;

    /* Buffer temporário para montar o texto de cada linha antes de enviá-lo ao display */
    char line[22];

    /* Apaga o conteúdo anterior da tela antes de desenhar o novo quadro */
    ssd1306_clear_screen(&s_dev, false);

    /* Página 0 (Topo): Cabeçalho com modo de operação ativo ([AUT] = Automático, [MAN] = Manual).
     * O parâmetro 'true' ativa o modo invertido (fundo branco com texto preto) para destacar o título.
     */
    snprintf(line, sizeof(line), "SMART HOME [%s]", data->auto_mode ? "AUT" : "MAN");
    ssd1306_display_text(&s_dev, 0, line, strlen(line), true);

    /* Página 2: Temperatura ambiente medida pelo sensor DHT11 com uma casa decimal */
    snprintf(line, sizeof(line), "Temp. Sala:%.1fC", data->temperature);
    ssd1306_display_text(&s_dev, 2, line, strlen(line), false);

    /* Página 3: Umidade relativa do ar medida pelo sensor DHT11 em valor inteiro percentual */
    snprintf(line, sizeof(line), "Umid. Sala:%.0f%%", data->humidity);
    ssd1306_display_text(&s_dev, 3, line, strlen(line), false);

    /* Página 4: Luminosidade ambiente medida pelo sensor LDR (IO1) em porcentagem */
    snprintf(line, sizeof(line), "Luminosid.:%.1f%%", data->luminosity_pct);
    ssd1306_display_text(&s_dev, 4, line, strlen(line), false);

    /* Página 6: Estado da iluminação RGB da sala (exibe o brilho % quando ligada ou "OFF" quando apagada) */
    if (data->light_on) {
        snprintf(line, sizeof(line), "Luz Sala: %d%%", data->brightness);
    } else {
        snprintf(line, sizeof(line), "Luz Sala: OFF");
    }
    ssd1306_display_text(&s_dev, 6, line, strlen(line), false);

    /* Página 7 (Base): Status resumido do Ar-Condicionado (ON/OFF) e do sensor de presença (SIM/NAO) */
    snprintf(line, sizeof(line), "AC:%s Pres:%s",
             data->ac_on ? "ON " : "OFF",
             data->motion ? "SIM" : "NAO");
    ssd1306_display_text(&s_dev, 7, line, strlen(line), false);
}
