```markdown
# Sistema de Controle de Casa Inteligente com ESP-RainMaker

[![Licença](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
[![Hardware](https://img.shields.io/badge/Hardware-Franzininho%20WiFi%20LAB01%20(ESP32--S2)-green.svg)](https://franzininho.com.br/)
[![Framework](https://img.shields.io/badge/Framework-ESP--IDF%20v5.x%20%7C%20ESP%20RainMaker-orange.svg)](https://rainmaker.espressif.com/)

---

## 📖 Descrição do Projeto

### Objetivo
Desenvolver um sistema completo de automação residencial utilizando a placa de desenvolvimento **Franzininho WiFi LAB01** (baseada no microcontrolador **ESP32-S2**) integrada ao ecossistema de nuvem **ESP RainMaker**. O projeto permite o controle remoto e local de iluminação RGB e climatização simulada, o monitoramento ambiental em tempo real, a execução de automações autônomas baseadas em sensores, a configuração de horários automáticos (*timers*) e a integração nativa com assistentes de voz (Amazon Alexa e Google Assistant)[cite: 18, 20].

### Funcionalidades Implementadas
* **Controle Completo de Iluminação RGB (`Luz Sala`):**
  * Ligar e desligar remotamente pelo aplicativo **ESP RainMaker** ou localmente pelo botão físico **SW1** (`GPIO 7`).
  * Ajuste contínuo de **brilho** (`0%` a `100%`) e **cores** no espaço HSV (Matiz `0–359°` e Saturação `0–100%`) via aplicativo móvel ou pelos botões físicos **SW2** (`+20%` brilho), **SW3** (`-20%` brilho) e **SW4** (ciclo entre Vermelho, Verde, Azul, Amarelo e Branco).
  * **Automação de Escurecimento Crítico (`LDR < 5%`):** Ao detectar queda de luminosidade abaixo de `5%` no sensor LDR (`GPIO 1`), o sistema aciona automaticamente o LED RGB em potência máxima (branco `100%`, `255, 255, 255`), emite **5 bipes de 200 ms** no buzzer passivo (`GPIO 17`) e envia um alerta push ao smartphone, liberando em seguida o LED para ajustes manuais pelos botões.
* **Monitoramento Ambiental e Climatização Inteligente (`Temperatura`, `Umidade` e `Ar-Condicionado`):**
  * Leitura contínua de temperatura (`°C`) e umidade relativa do ar (`%`) através do sensor digital **DHT11** (`GPIO 15`).
  * **Sinalização Térmica Visual:** Temperatura **> 27 °C** acende o **LED Laranja (`GPIO 33`)** e apaga o **LED Azul (`GPIO 21`)**; temperatura **< 27 °C** acende o **LED Azul (`GPIO 21`)** e apaga o **LED Laranja (`GPIO 33`)**.
  * **Automação de Climatização:** No modo automático (`[AUT]`), ultrapassar a temperatura limite (padrão `27.0 °C`, ajustável entre `18.0 °C` e `38.0 °C` via slider no app) liga automaticamente o dispositivo virtual **`Ar-Condicionado`** e envia uma notificação push de alerta.
* **Detecção de Presença / Movimento (`Presenca`):**
  * Simulada pelo botão físico **SW5** (`GPIO 3`). Quando o modo automático está ativo, a detecção de presença acende automaticamente a iluminação da sala e notifica o aplicativo.
* **Comutação de Modo de Operação (`[AUT]` / `[MAN]`):**
  * Alternância instantânea entre **Modo Automático** e **Modo Manual** pelo botão físico **SW6** (`GPIO 2`, com confirmação sonora de `80 ms`) ou pela chave **Auto Mode** no aplicativo.
* **Agendamentos (Timers), Cenas e Assistentes de Voz:**
  * Suporte nativo a **Schedules** (horários programados com sincronização automática de relógio via NTP), **Cenas** e telemetria **ESP Insights**.
  * Compatível com **Google Assistant** e **Amazon Alexa** por meio da integração oficial do ESP RainMaker para comandos de voz.
* **Interface Homem-Máquina (IHM) Local em Display OLED:**
  * Renderização em tempo real no display OLED **SSD1306** (`128x64` pixels via I2C) exibindo o modo ativo (`[AUT]` ou `[MAN]`), temperatura, umidade, luminosidade (`%`), status/brilho da luz, estado do ar-condicionado e detecção de presença[cite: 18, 19, 20, 27].

---

## 🏗️ Arquitetura do Sistema (Diagrama de Blocos)

```mermaid
flowchart TB
    subgraph CLOUD["☁️ Camada de Nuvem e Controle Remoto"]
        APP["📱 App ESP RainMaker<br/>(Android / iOS)"]
        VOICE["🗣️ Assistentes de Voz<br/>(Amazon Alexa / Google Assistant)"]
        RMAKER["🌐 ESP RainMaker Cloud<br/>(MQTT / TLS / OTA / Schedules / Insights)"]
        APP <--> RMAKER
        VOICE <--> RMAKER
    end

    subgraph MCU["🧠 Franzininho WiFi LAB01 (ESP32-S2)"]
        MAIN["app_main.c<br/>(Nó RainMaker & 6 Dispositivos Virtuais)"]
        DRIVER["app_driver.c<br/>(Regras de Automação & Tarefa FreeRTOS 1s)"]
        PERIPH["board_peripherals<br/>(Driver PWM LEDC, ADC1 & GPIOs)"]
        OLED_DRV["oled_display<br/>(Driver I2C0 & Renderização SSD1306)"]

        MAIN <--> DRIVER
        DRIVER --> PERIPH
        DRIVER --> OLED_DRV
    end

    subgraph SENSORS["📡 Bloco de Entradas e Sensores"]
        DHT["🌡️ Sensor DHT11<br/>(GPIO 15 - Temp / Umidade)"]
        LDR["☀️ Sensor LDR<br/>(GPIO 1 / ADC1_CH0)"]
        BTNS["🔘 Botões SW1..SW6 + BOOT<br/>(GPIO 7, 5, 6, 4, 3, 2, 0)"]
    end

    subgraph ACTUATORS["💡 Bloco de Saídas e Atuadores"]
        RGB["🌈 LED RGB Discreto<br/>(PWM 5 kHz: IO12=B, IO13=G, IO14=R)"]
        LEDS["🚦 LEDs Indicadores Térmicos<br/>(IO33=Laranja >27°C | IO21=Azul <27°C)"]
        BUZ["🔊 Buzzer Passivo<br/>(PWM 2.5 kHz - GPIO 17)"]
        OLED["🖥️ Display OLED SSD1306<br/>(I2C 400 kHz: IO8=SDA, IO9=SCL)"]
    end

    RMAKER <-->|"Wi-Fi 2.4 GHz / MQTT"| MAIN
    DHT -->|"One-Wire"| DRIVER
    LDR -->|"Sinal Analógico (0–3.3 V)"| PERIPH
    BTNS -->|"Interrupção / Pull-Up"| DRIVER
    PERIPH -->|"Sinais PWM"| RGB
    PERIPH -->|"Nível Lógico GPIO"| LEDS
    PERIPH -->|"Onda Quadrada"| BUZ
    OLED_DRV -->|"Barramento I2C"| OLED

```

### Detalhamento dos Blocos Funcionais

* **Bloco de Entradas e Sensores:**
* **DHT11 (`GPIO 15`):** Realiza a leitura digital de temperatura e umidade relativa do ar.
* **LDR (`GPIO 1` / `ADC1_CH0`):** Fornece a leitura analógica convertida em porcentagem de luminosidade ambiente (média de 8 amostras).
* **Botões Físicos (`SW1` a `SW6` + `BOOT`):** Permitem controle manual local da iluminação (`SW1–SW4`), simulação de presença (`SW5`), alternância entre modos `[AUT]` e `[MAN]` (`SW6`) e reset de Wi-Fi/fábrica (`BOOT`).


* **Unidade Central de Processamento (`ESP32-S2`):**
* **`board_peripherals`:** Camada de abstração de hardware responsável pelo ADC1, saídas digitais e canais PWM (LEDC) de 5 kHz para o LED RGB e 2,5 kHz para o buzzer.
* **`oled_display`:** Gerencia o barramento I2C a 400 kHz e formata as 8 páginas do display OLED SSD1306 (`128x64`).
* **`app_driver.c`:** Executa a tarefa periódica FreeRTOS (a cada 1 segundo) com as regras de automação térmica (`> 27 °C` / `< 27 °C`), alerta de escurecimento (`LDR < 5%`) e automação por presença.
* **`app_main.c`:** Inicializa NVS e Wi-Fi, cria o nó `"Casa Inteligente LAB01"` e sincroniza os 6 dispositivos virtuais (`Luz Sala`, `Temperatura`, `Umidade`, `Luminosidade`, `Ar-Condicionado` e `Presenca`) com a nuvem.


* **Bloco de Saídas e Atuadores:**
* **LED RGB (`GPIO 12, 13, 14`):** Simula a iluminação principal com controle de estado, brilho e cor no espaço HSV convertido para PWM.
* **LEDs Indicadores (`GPIO 33` e `GPIO 21`):** Sinalizam visualmente temperatura elevada (`> 27 °C`, Laranja) ou adequada (`< 27 °C`, Azul).
* **Buzzer Passivo (`GPIO 17`):** Emite 5 bipes de alerta quando a luminosidade cai abaixo de 5% e confirmação sonora ao alternar o modo automático.
* **Display OLED (`GPIO 8` e `GPIO 9`):** Exibe localmente o modo de operação, sensores e estado dos atuadores.


* **Camada de Nuvem e Controle Remoto:**
* **ESP RainMaker Cloud:** Intermedia a comunicação segura via Wi-Fi/TLS entre o ESP32-S2, o aplicativo móvel, os agendamentos horários (*Schedules*), atualizações OTA e os assistentes de voz (Amazon Alexa e Google Assistant).





---

## 🔄 Fluxograma de Funcionamento e Automação

```mermaid
flowchart TD
    START([Início / Boot ESP32-S2]) --> INIT_NVS["Inicializar NVS, Wi-Fi e Nó RainMaker"]
    INIT_NVS --> INIT_HW["Inicializar Periféricos (PWM, ADC, I2C OLED, Botões)"]
    INIT_HW --> LOOP_START(["Loop Tarefa Ambiental (a cada 1 segundo)"])

    LOOP_START --> READ_LDR["Ler Luminosidade LDR (GPIO 1 - Média 8 amostras)"]
    READ_LDR --> CHK_LDR{"Luminosidade < 5%?"}

    CHK_LDR -- "Sim (1ª transição)" --> ACT_DARK["Ligar LED RGB 100% Branco (255,255,255)<br/>Emitir 5 bipes de 200 ms + Alerta Push"]
    CHK_LDR -- "Não (> 8%)" --> RESET_LDR["Rearmar gatilho de baixa luminosidade"]
    ACT_DARK --> READ_DHT
    RESET_LDR --> READ_DHT

    READ_DHT["Ler Temperatura e Umidade (DHT11 - GPIO 15)"] --> CHK_TEMP{"Temperatura > 27 °C?"}

    CHK_TEMP -- "Sim (> 27 °C)" --> HOT_ON["Ligar LED Laranja (IO33) / Apagar LED Azul (IO21)"]
    HOT_ON --> CHK_AUTO_HOT{"Modo Auto [AUT] ativo?"}
    CHK_AUTO_HOT -- "Sim" --> AC_ON["Ligar Ar-Condicionado Virtual + Alerta"]
    CHK_AUTO_HOT -- "Não" --> UPDATE_UI

    CHK_TEMP -- "Não (< 27 °C)" --> COLD_ON["Ligar LED Azul (IO21) / Apagar LED Laranja (IO33)"]
    COLD_ON --> CHK_AUTO_COLD{"Modo Auto [AUT] ativo?"}
    CHK_AUTO_COLD -- "Sim" --> AC_OFF["Desligar Ar-Condicionado Virtual"]
    CHK_AUTO_COLD -- "Não" --> UPDATE_UI

    AC_ON --> UPDATE_UI
    AC_OFF --> UPDATE_UI

    UPDATE_UI["Atualizar Display OLED (128x64) e Nuvem RainMaker"] --> DELAY["Aguardar 1000 ms (vTaskDelay)"]
    DELAY --> LOOP_START

```

---

## 🛠️ Instruções de Instalação e Configuração

### 1. Configuração do Ambiente de Desenvolvimento (ESP-IDF + ESP RainMaker)

1. **Instalar o ESP-IDF (v5.0 ou superior):**
* Instale o toolchain oficial da Espressif através do [ESP-IDF Installer](https://dl.espressif.com/dl/esp-idf/) ou da extensão **Espressif IDF** no Visual Studio Code.




2. **Configurar o SDK do ESP RainMaker:**
* Clone o repositório oficial do ESP RainMaker e configure a variável de ambiente `RMAKER_PATH` apontando para a pasta raiz do SDK:
```bash
git clone --recursive [https://github.com/espressif/esp-rainmaker.git](https://github.com/espressif/esp-rainmaker.git)

```


* **Windows (PowerShell):**
```powershell
$env:RMAKER_PATH = "C:\Espressif\esp-rainmaker"

```


* **Linux / macOS:**
```bash
export RMAKER_PATH=~/esp/esp-rainmaker

```






3. **Instalar Bibliotecas Externas de Periféricos (SSD1306 e DHT11):**
* Clone as bibliotecas de suporte ao display OLED I2C e ao sensor DHT11 no diretório `%USERPROFILE%\esp\` (ou defina as variáveis `SSD1306_PATH` e `ESP_IDF_LIB_PATH` conforme configurado no `CMakeLists.txt`):
```bash
cd %USERPROFILE%\esp
git clone [https://github.com/nopnop2002/esp-idf-ssd1306.git](https://github.com/nopnop2002/esp-idf-ssd1306.git)
git clone [https://github.com/UncleRus/esp-idf-lib.git](https://github.com/UncleRus/esp-idf-lib.git) esp-idf-lib-master

```





### 2. Compilação e Gravação na Placa (Execução)

No terminal do **ESP-IDF**, navegue até o diretório raiz do projeto e execute os comandos abaixo:

```bash
# 1. Definir o alvo de compilação para o ESP32-S2 (Franzininho WiFi LAB01)
idf.py set-target esp32s2

# 2. (Opcional) Verificar opções de partição e Wi-Fi no menuconfig
# O projeto utiliza a tabela partitions_4mb_optimised.csv
idf.py menuconfig

# 3. Compilar o firmware
idf.py build

# 4. Gravar na placa e abrir o monitor serial (substitua COM10 pela porta serial correspondente)
idf.py -p COM10 flash monitor

```

### 3. Configuração do Ambiente no Aplicativo ESP RainMaker e Assistentes de Voz

1. **Conta e Aplicativo Móvel:**
* Instale o aplicativo **ESP RainMaker** ([Android - Google Play](https://play.google.com/store/apps/details?id=com.espressif.rainmaker) | [iOS - App Store](https://apps.apple.com/app/esp-rainmaker/id1497491540)) e crie uma conta gratuita.


2. **Provisionamento Wi-Fi via QR Code:**
* Ao ligar a placa pela primeira vez, um **QR Code ASCII** será exibido no monitor serial (`Provisioning QR : ...`).
* No aplicativo ESP RainMaker, toque em **`+` (Add Device)**, escaneie o QR Code na tela do computador e forneça as credenciais da sua rede **Wi-Fi 2,4 GHz**.
* Concluído o pareamento, o nó **`Casa Inteligente LAB01`** surgirá no painel principal com os 6 dispositivos virtuais: **`Luz Sala`**, **`Temperatura`**, **`Umidade`**, **`Luminosidade`**, **`Ar-Condicionado`** e **`Presenca`**.


3. **Configuração de Agendamentos (Timers) e Cenas:**
* **Schedules:** Acesse a aba *Schedules* no app para agendar horários e dias da semana em que a **`Luz Sala`** deve ligar/desligar automaticamente ou assumir uma cor/brilho específicos.
* **Scenes:** Acesse a aba *Scenes* para criar perfis rápidos (ex.: *"Modo Noturno"* com brilho reduzido ou *"Modo Estudo"* com luz branca em `100%`).


4. **Integração com Assistentes de Voz:**
* **Amazon Alexa:** No app Alexa, vá em *Mais* > *Skills e Jogos*, busque por **ESP RainMaker**, ative a skill e faça login com sua conta RainMaker.
* **Google Assistant:** No app Google Home, vá em *Dispositivos* > *Adicionar* > *Funciona com o Google*, busque por **ESP RainMaker** e vincule sua conta.





---

## 🎮 Exemplos de Funcionamento e Detalhes de Operação

### Mapeamento de Pinos da Franzininho WiFi LAB01

| Periférico / Função | Pino (ESP32-S2) | Interface / Modo | Operação |
| --- | --- | --- | --- |
| **LED RGB (Azul / Verde / Vermelho)** | `GPIO 12 / 13 / 14` | PWM LEDC (`5 kHz`, 8 bits) | Iluminação principal com controle HSV |
| **Sensor LDR** | `GPIO 1` | `ADC1_CH0` (13 bits) | Mede luminosidade ambiente (`0.0%` a `100.0%`) |
| **Sensor DHT11** | `GPIO 15` | Digital One-Wire | Lê temperatura (`°C`) e umidade (`%`) a cada `1 s` |
| **Buzzer Passivo** | `GPIO 17` | PWM LEDC (`2,5 kHz`) | Emite 5 bipes de `200 ms` se `LDR < 5%` |
| **LED Laranja / LED Azul** | `GPIO 33 / 21` | Saída Digital (GPIO) | Laranja ON se `Temp > 27 °C`; Azul ON se `Temp < 27 °C` |
| **Display OLED SSD1306** | `GPIO 8 (SDA) / 9 (SCL)` | I2C0 Fast Mode (`400 kHz`) | Painel local (`128x64` pixels, 8 páginas) |
| **Botão SW1** | `GPIO 7` | Entrada Pull-Up | Liga ou desliga o LED RGB |
| **Botão SW2 / SW3** | `GPIO 5 / 6` | Entrada Pull-Up | Aumenta (`+20%`) ou reduz (`-20%`) o brilho do RGB |
| **Botão SW4** | `GPIO 4` | Entrada Pull-Up | Alterna cores: Vermelho → Verde → Azul → Amarelo → Branco |
| **Botão SW5** | `GPIO 3` | Entrada Pull-Up | Simula presença (acende luz se modo `[AUT]` ativo) |
| **Botão SW6** | `GPIO 2` | Entrada Pull-Up | Alterna entre Modo Automático `[AUT]` e Manual `[MAN]` |
| **Botão BOOT** | `GPIO 0` | Entrada Pull-Up | Segurar `> 3 s` reseta Wi-Fi; `> 10 s` reseta de fábrica

 |

### Cenários Práticos de Operação

1. **Modo Automático (`SMART HOME [AUT]`) vs. Modo Manual (`SMART HOME [MAN]`):**
* O sistema inicia em modo automático (`g_auto_mode = true`), exibindo `SMART HOME [AUT]` na linha superior invertida do display OLED.
* Ao pressionar **SW6** (ou alternar a chave **Auto Mode** dentro do dispositivo `Ar-Condicionado` no app), o sistema emite um bipe de `80 ms` e muda para `SMART HOME [MAN]`.
* Em **`[AUT]`**: pressionar **SW5** (presença) acende automaticamente a `Luz Sala` se estiver apagada, e temperaturas acima de `27.0 °C` acionam automaticamente o `Ar-Condicionado`.
* Em **`[MAN]`**: o monitoramento ambiental, os LEDs indicadores (`IO33`/`IO21`) e o OLED continuam funcionando normalmente, mas o acionamento da luz por presença e do ar-condicionado fica sob controle manual do usuário.


2. **Alerta Automático de Baixa Luminosidade (`LDR < 5%`):**
* Quando a luminosidade ambiente medida no `GPIO 1` cai abaixo de `5%`, uma trava de transição única (`ldr_low_triggered`) aciona o LED RGB em branco máximo (`255, 255, 255`), toca **5 bipes de 200 ms** espaçados por `200 ms` e envia um alerta push ao celular.
* Após os 5 bipes, o controle do LED RGB permanece livre para que o usuário desligue ou altere a cor/brilho pelos botões **SW1–SW4** ou pelo app; o gatilho só é rearmado quando a luminosidade ultrapassa `8%` (histerese de `3%`).


3. **Controle por Voz e Sincronização Bidirecional:**
* Qualquer alteração feita nos botões físicos (**SW1–SW6**) é imediatamente reportada à nuvem (`esp_rmaker_param_update_and_report`), mantendo o aplicativo e os assistentes de voz sincronizados. Comandos como *"Alexa, ligar Luz Sala"* ou *"Ok Google, mudar Luz Sala para azul"* refletem instantaneamente no hardware e no display OLED.





---

## 🧠 Conceitos Técnicos Aplicados e Justificativa das Escolhas Tecnológicas

### Conceitos Técnicos Aplicados

* **Programação Concorrente em Tempo Real (FreeRTOS):** Separação entre a pilha de rede/MQTT do ESP RainMaker, o tratamento assíncrono de interrupções e debounce dos botões (`espressif/button`) e a tarefa periódica dedicada (`sensors_monitor_task` com período determinístico de `1000 ms` via `vTaskDelay`), evitando bloqueios na comunicação com a nuvem.
* **Modulação por Largura de Pulso (PWM via Periférico LEDC):** Geração de sinais PWM por hardware em **5 kHz** (8 bits) para os três canais do LED RGB — eliminando cintilação (*flicker*) perceptível ao olho humano — e onda quadrada de **2,5 kHz** (10 bits, duty cycle `50%`) para excitação sonora do buzzer passivo sem sobrecarga da CPU.
* **Conversão de Espaço de Cores (HSV para RGB):** Transformação matemática do modelo perceptivo **HSV** (*Hue, Saturation, Value*), utilizado nativamente pelo ESP RainMaker e assistentes de voz, para valores lineares de duty cycle **RGB** (`0–255`), permitindo controle independente de tonalidade, pureza de cor e luminosidade.
* **Filtragem Digital e Controle com Histerese:** Aquisição analógica no **ADC1 (13 bits)** com média aritmética de 8 amostras para atenuação de ruído elétrico no LDR, associada a uma banda de histerese de `3%` (`< 5%` dispara, `> 8%` rearma) para impedir disparos repetitivos (*chattering*) do alarme sonoro.
* **Arquitetura Modular em Componentes ESP-IDF:** Desacoplamento entre a camada de nuvem (`main/app_main.c`), regras de automação e controle (`main/app_driver.c`), driver de periféricos (`components/board_peripherals`) e driver gráfico (`components/oled_display`).



### Justificativa das Escolhas Tecnológicas

| Tecnologia / Escolha | Justificativa Técnica |
| --- | --- |
| **Franzininho WiFi LAB01 (ESP32-S2)** | Placa de desenvolvimento nacional com ESP32-S2 e periféricos integrados (LED RGB, DHT11, LDR, buzzer, display OLED I2C e 6 botões), eliminando falhas de mau contato em protoboard e garantindo reprodutibilidade do hardware. |
| **ESP-IDF (C nativo) em vez de Arduino** | Proporciona controle direto e determinístico sobre periféricos de hardware (`ledc`, `adc_oneshot`, `i2c`), gerenciamento preciso de tarefas FreeRTOS e suporte nativo de primeira linha ao SDK do ESP RainMaker. |
| **ESP RainMaker (Nuvem AWS IoT Serverless)** | Elimina a necessidade de configurar servidores MQTT próprios ou brokers de terceiros, entregando provisionamento seguro via QR Code (PoP), OTA, agendamento horário, cenas, telemetria (*ESP Insights*) e integração pronta com Alexa e Google Assistant. |
| **Tabela de Partições Otimizada (`4 MB`)** | O arquivo `partitions_4mb_optimised.csv` dimensiona a memória Flash de `4 MB` do ESP32-S2 para comportar simultaneamente a pilha TLS/MQTT, drivers gráficos OLED e suporte a atualizações remotas OTA. |
| **Driver `adc_oneshot` (ESP-IDF v5.x)** | Adoção da API moderna `esp_adc/adc_oneshot.h` no lugar das APIs legadas de ADC, assegurando compatibilidade com o ESP-IDF v5+ e estabilidade na leitura analógica do sensor LDR.

 |

---

## 📂 Estrutura do Repositório

```text
Projeto_Smart-Home-Control-System/
├── CMakeLists.txt                  # Configuração raiz do projeto CMake / ESP-IDF
├── LICENSE                         # Licença Open Source Apache 2.0
├── README.md                       # Documentação completa, diagramas e guias
├── partitions.csv                  # Tabela de partições padrão
├── partitions_4mb_optimised.csv    # Tabela de partições otimizada (4 MB Flash + OTA)
├── sdkconfig.defaults              # Configurações padrão do firmware RainMaker
├── components/
│   ├── board_peripherals/          # Driver de baixo nível (PWM RGB, Buzzer, LEDs, ADC LDR)
│   │   ├── CMakeLists.txt
│   │   ├── board_peripherals.c
│   │   └── include/board_peripherals.h
│   └── oled_display/               # Driver gráfico do display OLED SSD1306 (I2C)
│       ├── CMakeLists.txt
│       ├── oled_display.c
│       └── include/oled_display.h
└── main/
    ├── CMakeLists.txt              # Registro dos fontes principais e dependências
    ├── idf_component.yml           # Dependências gerenciadas (ESP RainMaker, button)
    ├── Kconfig.projbuild           # Opções de configuração no menuconfig
    ├── app_priv.h                  # Constantes globais e protótipos internos
    ├── app_main.c                  # Inicialização NVS, Wi-Fi e dispositivos virtuais RainMaker
    └── app_driver.c                # Lógica de automação, leitura de sensores e botões físicos[cite: 18]

```

---

## ✅ Resultados Esperados

* **Controle Remoto e Local da Iluminação:** Acionamento instantâneo de ligar/desligar, ajuste fino de brilho (`0–100%`) e seleção completa de cores RGB via smartphone, comandos de voz ou botões físicos **SW1–SW4**.
* **Telemetria Ambiental em Tempo Real:** Visualização contínua de temperatura, umidade e luminosidade tanto no display OLED local quanto nos gráficos históricos do aplicativo RainMaker.
* **Automações Inteligentes:** Resposta autônoma a eventos de presença (botão **SW5**), variações térmicas acima/abaixo de `27.0 °C` (LEDs indicadores e ar-condicionado simulado) e escurecimento crítico abaixo de `5%` (iluminação máxima + alerta sonoro de 5 bipes).



---

## 📄 Licença

Este projeto é distribuído sob a **Apache License 2.0** — consulte o arquivo [LICENSE](https://www.google.com/search?q=LICENSE) para obter os termos completos de uso, modificação e distribuição.

```

```
