# Medições de tempo de resposta

Ambiente: projeto no Wokwi (ESP32 DevKitC V4), broker `broker.hivemq.com`, navegador Google Chrome no macOS, simulador rodando a ~100% da velocidade real. Data: 06/12/2026.

## Método
Os tempos foram medidos com o relógio do computador (`Date.now()`), no mesmo navegador em que a simulação rodava, por um cliente MQTT sobre WebSocket conectado ao mesmo broker.

- **Sensor → plataforma MQTT:** instante em que a leitura do MQ-2 aparece no Monitor Serial (logo após `analogRead`) até a chegada da mensagem `alex/ar/nivel` no cliente MQTT. Concentração simulada: 13.804 ppm (nível de 74%, exaustor ligado automaticamente).
- **Comando → atuador:** instante da publicação do comando em `alex/ar/exaustor/comando` até o firmware registrar no Monitor Serial a mudança do relé (`Exaustor LIGADO`/`DESLIGADO`).

Como medida complementar, o próprio firmware mede o tempo de ida e volta da leitura (publica em `alex/ar/nivel`, que ele mesmo assina) e mostra o resultado no Monitor Serial e no tópico `alex/ar/medicao/sensor`.

## Dados
| Nº | Sensor → plataforma MQTT (ms) | Comando → atuador (ms) | Comando | Ida e volta no firmware (ms) |
|---|---|---|---|---|
| 1 | 431 | 411 | OFF | 496 |
| 2 | 387 | 347 | ON | 392 |
| 3 | 254 | 504 | OFF | 323 |
| 4 | 247 | 303 | ON | 370 |
| **Média** | **329,8** | **391,3** | | **395,3** |

Dentro do ESP32, o tempo entre a chegada do comando e a atualização do relé (incluindo a publicação do estado) foi de 2,7 a 3,0 ms. Quase todo o tempo medido é, portanto, rede: Wi-Fi simulado, gateway do Wokwi, internet e broker público.

![Tempos de resposta](imagens/tempos_resposta.png)
