# ArSeguro: monitoramento de gases e fumaça com exaustão automática (IoT + MQTT)

Projeto da disciplina **Objetos Inteligentes Conectados**, Faculdade de Computação e Informática, Universidade Presbiteriana Mackenzie.

- **Autor:** Alexandre Eliezer Fortes
- **Professor:** Wallace Santana · **Tutor mediador:** André Luís de Oliveira
- **Tema (ODS 3, meta 3.9):** reduzir mortes e doenças causadas pela poluição do ar e por produtos químicos perigosos

O ArSeguro mede gases inflamáveis, monóxido de carbono e fumaça em ambientes internos. Quando o nível de gás sobe, ele liga um exaustor sozinho. O nível de gás e o estado do exaustor são publicados num broker MQTT pela internet, e o exaustor também aceita comandos remotos. O protótipo foi montado e testado no simulador **Wokwi**, que dá ao ESP32 uma conexão real à internet. O hardware foi especificado para montagem física (veja [docs/hardware.md](docs/hardware.md)).

- **Simulação no Wokwi:** https://wokwi.com/projects/479704310722247681
- **Vídeo de demonstração (YouTube):** link no artigo da disciplina

![Circuito no Wokwi](docs/imagens/circuito_wokwi.png)

## Como funciona

1. Ao ligar, o ESP32 calibra o sensor MQ-2: faz 20 leituras em ar limpo e guarda a média como referência (L_ar).
2. A cada 2 s, lê o sensor no GPIO34 (A/D de 12 bits) e calcula o nível de gás acima do ar limpo:
   `N = (L − L_ar) / (4095 − L_ar) × 100`, limitado entre 0 e 100%.
3. No modo automático, liga o exaustor (relé no GPIO26) quando **N ≥ 40%** e desliga quando **N ≤ 15%** (histerese).
4. Publica o nível e o estado no broker MQTT e recebe os comandos `ON`, `OFF` e `AUTO`.
5. A decisão é tomada no próprio ESP32, então a exaustão continua funcionando mesmo sem internet.

![Fluxograma](docs/imagens/fluxograma.png)

## Hardware

| Componente | Função | Na simulação |
|---|---|---|
| ESP32 DevKitC V4 | Controlador, Wi-Fi e cliente MQTT | ESP32 DevKitC V4 |
| Sensor de gás MQ-2 (módulo) | Detecta gases inflamáveis, CO e fumaça (saída AOUT) | wokwi-gas-sensor |
| Módulo relé de 1 canal | Liga e desliga o exaustor | wokwi-relay-module |
| Exaustor 12 V CC + fonte própria | Atuador: renova o ar do ambiente | LED verde + resistor de 220 Ω |
| Divisor resistivo 10 kΩ / 20 kΩ | Reduz a saída do MQ-2 de 5 V para ~3,3 V | não necessário |
| Conversor de nível lógico 3,3 V ↔ 5 V | Adapta o sinal do ESP32 à entrada do relé | não necessário |
| Resistor de 10 kΩ (pull-down) | Mantém o LED apagado quando o relé abre | usado na simulação |

Detalhes, ligações e cuidados elétricos: [docs/hardware.md](docs/hardware.md).

## Comunicação (MQTT)

- **Broker:** `broker.hivemq.com`, porta `1883` (MQTT 3.1.1 sobre TCP/IP), pela rede `Wokwi-GUEST` do simulador
- **Cliente de monitoramento:** HiveMQ Websockets Client (https://www.hivemq.com/demos/websocket-client/), porta 8884 com TLS
- **Biblioteca no ESP32:** PubSubClient (Nick O'Leary)

| Tópico | Direção | Conteúdo | QoS |
|---|---|---|---|
| `alex/ar/nivel` | ESP32 publica | nível de gás N (%) | 0 |
| `alex/ar/exaustor/estado` | ESP32 publica (mensagem retida) | `LIGADO` ou `DESLIGADO` | 0 |
| `alex/ar/exaustor/comando` | ESP32 assina | `ON`, `OFF` ou `AUTO` | 1 |
| `alex/ar/medicao/sensor` | ESP32 publica | `n;ms`: tempo sensor → broker → assinante | 0 |

Detalhes do protocolo, da sessão persistente e do tratamento de reconexão: [docs/comunicacao-mqtt.md](docs/comunicacao-mqtt.md).

## Como reproduzir

**No Wokwi (sem hardware):**
1. Abra https://wokwi.com/projects/479704310722247681, ou crie um projeto ESP32 e copie os arquivos da pasta [`firmware/`](firmware) (`sketch.ino`, `diagram.json`, `libraries.txt`).
2. Clique em **Start the simulation** e espere aparecer `Conectando ao broker MQTT... conectado!` no Monitor Serial.
3. Abra o HiveMQ Websockets Client, conecte em `broker.hivemq.com` (porta 8884, SSL) e assine `alex/ar/#`.
4. Clique no sensor MQ-2 e arraste o controle de ppm para cima: o nível sobe e o exaustor (LED) liga.
5. Publique `ON`, `OFF` ou `AUTO` no tópico `alex/ar/exaustor/comando` para controlar o exaustor remotamente.

**Com hardware físico (Arduino IDE 2):**
1. Instale o pacote de placas *esp32* da Espressif e a biblioteca *PubSubClient*.
2. Abra `firmware/sketch.ino` e troque `WIFI_SSID`/`WIFI_SENHA` pela sua rede. Mude `CLIENT_ID` e o prefixo dos tópicos para não conflitar com outros usuários do broker público.
3. Monte o circuito de [docs/hardware.md](docs/hardware.md) e aguarde 20 a 30 s de pré-aquecimento do MQ-2 antes da calibração.
4. Grave o firmware na placa (ESP32 Dev Module) e acompanhe o Monitor Serial a 115200 baud.

## Resultados das medições

Tempos medidos em tempo real (relógio do computador), com o simulador rodando a ~100% da velocidade:

| Medida | Sensor → plataforma MQTT (ms) | Comando → atuador (ms) |
|---|---|---|
| 1 | 431 | 411 |
| 2 | 387 | 347 |
| 3 | 254 | 504 |
| 4 | 247 | 303 |
| **Média** | **329,8** | **391,3** |

![Tempos de resposta](docs/imagens/tempos_resposta.png)

Método e dados completos: [docs/medicoes.md](docs/medicoes.md).

## Estrutura do repositório

```
firmware/
  sketch.ino       código do ESP32 (C/C++, núcleo Arduino)
  diagram.json     circuito do Wokwi
  libraries.txt    bibliotecas usadas pelo Wokwi
docs/
  hardware.md            componentes, ligações e montagem física
  comunicacao-mqtt.md    interfaces, protocolo e tópicos
  medicoes.md            procedimento e dados das medições de tempo
  imagens/               figuras usadas no README e no artigo
```

## Licença

Uso acadêmico. Código livre para estudo e adaptação, com citação do autor.
