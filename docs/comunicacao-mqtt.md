# Interfaces, protocolo e módulo de comunicação

## Módulo de comunicação
O ESP32 tem Wi-Fi integrado. O firmware usa a biblioteca `WiFi.h` (núcleo Arduino-ESP32) para entrar na rede e a biblioteca **PubSubClient** para falar MQTT sobre um `WiFiClient` (TCP). No Wokwi, a rede é a `Wokwi-GUEST` (sem senha, canal 6), que o simulador liga à internet pelo seu gateway IoT.

Pilha usada: **MQTT 3.1.1 → TCP → IP → Wi-Fi 802.11**.

## Broker e clientes
| Papel | Quem | Endereço |
|---|---|---|
| Broker | HiveMQ público | `broker.hivemq.com:1883` (TCP) |
| Cliente embarcado | ESP32 (`CLIENT_ID = alex-ar-esp32`) | publica e assina |
| Cliente de monitoramento | HiveMQ Websockets Client (navegador) | `broker.hivemq.com:8884` (WebSocket + TLS) |

O MQTT segue o modelo publicação/assinatura: o ESP32 e o cliente web não se conectam um ao outro. Os dois se conectam ao broker, que repassa cada mensagem a quem assina o tópico.

## Tópicos
| Tópico | Direção | Payload | QoS | Retida |
|---|---|---|---|---|
| `alex/ar/nivel` | ESP32 → broker | nível de gás, inteiro de 0 a 100 | 0 | não |
| `alex/ar/exaustor/estado` | ESP32 → broker | `LIGADO` / `DESLIGADO` | 0 | sim |
| `alex/ar/exaustor/comando` | cliente → ESP32 | `ON` / `OFF` / `AUTO` (maiúsculas ou minúsculas) | 1 | não |
| `alex/ar/medicao/sensor` | ESP32 → broker | `n;ms` (número da medida; tempo em ms) | 0 | não |

O ESP32 também assina `alex/ar/nivel` para receber de volta a própria leitura e medir o tempo de ida e volta pelo broker.

## Comandos
- `ON`: liga o exaustor e passa ao modo manual.
- `OFF`: desliga o exaustor e passa ao modo manual.
- `AUTO`: volta ao controle automático (liga com N ≥ 40%, desliga com N ≤ 15%).

Após cada comando, o ESP32 publica o estado em `alex/ar/exaustor/estado`, o que serve de confirmação para o cliente.

## Confiabilidade
- **QoS 1 nos comandos:** o broker reenvia o comando até o ESP32 confirmar o recebimento.
- **Sessão persistente:** o ESP32 conecta com ID fixo e `cleanSession = false`. Se a conexão cair, o broker guarda os comandos QoS 1 e entrega na reconexão.
- **Mensagem retida no estado:** quem se conecta depois recebe o estado atual do exaustor.
- **Reconexão sem bloqueio:** o firmware tenta reconectar a cada 5 s sem parar as leituras, e o controle automático continua funcionando sem internet.

## Principais funções do firmware
| Função | O que faz |
|---|---|
| `calibrarSensor()` | 20 leituras em ar limpo; guarda a média como referência |
| `calcularNivel(leitura)` | converte a leitura do A/D em nível de 0 a 100% acima do ar limpo |
| `ligarExaustor(ligar, confirmar)` | aciona o relé e publica o estado |
| `tratarComando(comando)` | interpreta ON/OFF/AUTO |
| `tratarEcoDoNivel()` | calcula o tempo sensor → broker → assinante |
| `aoReceberMensagem(...)` | callback do PubSubClient; separa os tópicos |
| `conectarMQTT()` | conecta ao broker, assina os tópicos e publica o estado |

## Testando pela linha de comando (opcional)
Com o Mosquitto instalado:
```
mosquitto_sub -h broker.hivemq.com -t "alex/ar/#" -v
mosquitto_pub -h broker.hivemq.com -t "alex/ar/exaustor/comando" -m ON -q 1
```
