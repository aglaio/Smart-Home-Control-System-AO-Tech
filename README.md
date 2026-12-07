# Sistema de Controle de Casa Inteligente com ESP-RainMaker: AO Tech

[![Licença](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
[![Hardware](https://img.shields.io/badge/Hardware-Franzininho%20WiFi%20LAB01%20(ESP32--S2)-green.svg)](https://franzininho.com.br/)
[![Framework](https://img.shields.io/badge/Framework-ESP--IDF%20v5.x%20%7C%20ESP%20RainMaker-orange.svg)](https://rainmaker.espressif.com/)

## 📖 Descrição do Projeto

### Objetivo
Desenvolver um sistema completo de automação residencial baseado na placa de desenvolvimento **Franzininho WiFi LAB01** (microcontrolador **ESP32-S2**) integrada ao ecossistema de nuvem **ESP RainMaker**. O projeto permite o monitoramento ambiental em tempo real, o controle remoto e local de iluminação RGB e climatização simulada, a execução de automações autônomas baseadas em sensores e a integração nativa com agendamentos e assistentes de voz (Amazon Alexa e Google Assistant).

### Funcionalidades Implementadas
* **Controle Completo de Iluminação RGB (`Luz Sala`):**
  * Acionamento remoto (ligar/desligar) pelo aplicativo **ESP RainMaker** ou localmente pelo botão físico **SW1** (`GPIO 7`).
  * Ajuste contínuo de **brilho** (0% a 100%) e **cores** no modelo HSV (Matiz `0–359°` e Saturação `0–100%`) via aplicativo ou pelos botões físicos **SW2** (`+20%` brilho), **SW3** (`-20%` brilho) e **SW4** (ciclo entre Vermelho, Verde, Azul, Amarelo e Branco).
  * **Automação de Escurecimento Crítico (LDR < 5%):** Ao detectar queda de luminosidade abaixo de 5% no sensor LDR (`GPIO 1`), o sistema aciona automaticamente o LED RGB em potência máxima (branco 100%, `255, 255, 255`), emite **5 bipes de 200 ms** no buzzer passivo (`GPIO 17`) e envia um alerta push ao smartphone, liberando imediatamente o LED para ajustes manuais posteriores.
* **Monitoramento Ambiental e Climatização (`Temperatura`, `Umidade` e `Ar-Condicionado`):**
  * Aquisição contínua de temperatura (`°C`) e umidade relativa do ar (`%`) através do sensor digital **DHT11** (`GPIO 15`).
  * **Sinalização Térmica Visual:** Temperatura **> 27 °C** acende o **LED Laranja (`GPIO 33`)** e apaga o **LED Azul (`GPIO 21`)**; temperatura **< 27 °C** acende o **LED Azul (`GPIO 21`)** e apaga o **LED Laranja (`GPIO 33`)**.
  * **Automação do Ar-Condicionado:** No modo automático (`[AUT]`), ao ultrapassar a temperatura limite (padrão `27.0 °C`, configurável entre `18.0 °C` e `38.0 °C` via slider no app), o sistema liga automaticamente o ar-condicionado virtual e envia uma notificação push de alerta.
* **Detecção de Presença / Movimento (`Presenca`):**
  * Simulada pelo botão físico **SW5** (`GPIO 3`). Quando o modo automático está habilitado, a detecção de presença acende automaticamente a iluminação da sala e notifica a nuvem.
* **Alternância de Modo de Operação (`[AUT]` / `[MAN]`):**
  * Comutação instantânea entre **Modo Automático** e **Modo Manual** pelo botão físico **SW6** (`GPIO 2`, com confirmação sonora de 80 ms) ou pela chave **Auto Mode** no aplicativo.
* **Agendamentos (Timers), Cenas e Assistentes de Voz:**
  * Suporte nativo a **Schedules** (horários programados com sincronização NTP), **Cenas** e telemetria **ESP Insights**.
  * Compatível com **Google Assistant** e **Amazon Alexa** para comandos de voz sobre a iluminação e dispositivos cadastrados.
* **Interface Local (IHM) em Display OLED:**
  * Renderização em tempo real no display OLED **SSD1306** (`128x64` pixels via I2C) exibindo o modo ativo (`[AUT]`/`[MAN]`), temperatura, umidade, luminosidade (%), estado/brilho da luz, status do AC e presença.

---

## 🏗️ Arquitetura do Sistema (Diagrama de Blocos)

```mermaid
flowchart TB
    subgraph CLOUD["☁️ Nuvem IoT & Controle Remoto"]
        APP["📱 App ESP RainMaker<br/>(Android / iOS)"]
        VOICE["🗣️ Assistentes de Voz<br/>(Alexa / Google Assistant)"]
        RMAKER["🌐 ESP RainMaker Cloud<br/>(MQTT / TLS / OTA / Schedules / Insights)"]
        APP <--> RMAKER
        VOICE <--> RMAKER
    end

    subgraph MCU["🧠 Franzininho WiFi LAB01 (ESP32-S2)"]
        MAIN["app_main.c<br/>(Nó RainMaker & Dispositivos Virtuais)"]
        DRIVER["app_driver.c<br/>(Regras de Automação & Tarefa FreeRTOS)"]
        PERIPH["board_peripherals<br/>(Driver PWM LEDC, ADC1 & GPIOs)"]
        OLED_DRV["oled_display<br/>(Driver I2C & Renderização SSD1306)"]

        MAIN <--> DRIVER
        DRIVER --> PERIPH
        DRIVER --> OLED_DRV
    end

    subgraph SENSORS["📡 Entradas & Sensores"]
        DHT["🌡️ Sensor DHT11<br/>(GPIO 15 - Temp / Umidade)"]
        LDR["☀️ Sensor LDR<br/>(GPIO 1 / ADC1_CH0)"]
        BTNS["🔘 6 Botões SW1..SW6 + BOOT<br/>(GPIO 7, 5, 6, 4, 3, 2, 0)"]
    end

    subgraph ACTUATORS["💡 Saídas & Atuadores"]
        RGB["🌈 LED RGB Discreto<br/>(PWM: IO12=B, IO13=G, IO14=R)"]
        LEDS["🚦 LEDs Indicadores<br/>(IO33=Laranja >27°C | IO21=Azul <27°C)"]
        BUZ["🔊 Buzzer Passivo<br/>(PWM 2.5 kHz - GPIO 17)"]
        OLED["🖥️ Display OLED SSD1306<br/>(I2C: IO8=SDA, IO9=SCL)"]
    end

    RMAKER <-->|"Wi-Fi / MQTT"| MAIN
    DHT --> DRIVER
    LDR --> PERIPH
    BTNS --> DRIVER
    PERIPH --> RGB
    PERIPH --> LEDS
    PERIPH --> BUZ
    OLED_DRV --> OLED
