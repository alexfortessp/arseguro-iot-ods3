# Hardware do ArSeguro

## Componentes

### ESP32 DevKitC V4
Placa de desenvolvimento baseada no módulo ESP32-WROOM-32 (Espressif). Tem Wi-Fi 802.11 b/g/n integrado, lógica de 3,3 V e conversor A/D de 12 bits (0 a 4095). É o controlador do sistema e o módulo de comunicação: a pilha TCP/IP e o Wi-Fi ficam no próprio chip, então não é preciso um módulo de rede separado.
- O sensor vai no **GPIO34**, que pertence ao ADC1. O ADC2 não pode ser usado enquanto o Wi-Fi está ligado.
- O relé é comandado pelo **GPIO26**.

### Sensor de gás MQ-2 (módulo)
Sensor semicondutor para GLP, propano, hidrogênio, metano, monóxido de carbono e fumaça. O módulo tem saída analógica (AOUT), cuja tensão sobe com a concentração, e saída digital (DOUT) com limiar ajustável. O projeto usa a AOUT.
- Alimentação de 5 V; o aquecedor interno precisa de 20 a 30 s de pré-aquecimento.
- A resposta varia entre unidades, por isso o firmware calibra o sensor em ar limpo ao ligar.

### Módulo relé de 1 canal
Chave eletromecânica comandada pelo ESP32. Quando o IN recebe nível alto, o contato COM se liga ao NO (normalmente aberto) e alimenta o exaustor. Bobina de 5 V.

### Exaustor (atuador)
Ventilador de 12 V CC com fonte própria, que retira o ar contaminado. Na simulação, é representado por um LED verde com resistor de 220 Ω.

### Componentes de adaptação (apenas no protótipo físico)
- **Divisor resistivo 10 kΩ / 20 kΩ:** reduz a saída AOUT do MQ-2 (até 5 V) para no máximo ~3,3 V, a faixa do A/D do ESP32.
- **Conversor de nível lógico bidirecional 3,3 V ↔ 5 V:** adapta o sinal do GPIO26 à entrada do relé.
- **Resistor de 10 kΩ (pull-down):** colocado na saída NO do relé. No simulador, garante que o LED apague quando o relé abre (sem ele, o LED ficava sem referência e permanecia aceso).

## Ligações na simulação (Wokwi)

| Componente | Pino | Ligado a |
|---|---|---|
| Sensor MQ-2 | VCC / GND | 5V / GND do ESP32 |
| Sensor MQ-2 | AOUT | GPIO34 |
| Módulo relé | VCC / GND | 5V / GND do ESP32 |
| Módulo relé | IN | GPIO26 |
| Módulo relé | COM | 5V do ESP32 |
| Módulo relé | NO | Resistor de 220 Ω → anodo do LED; pull-down de 10 kΩ → GND |
| LED (exaustor) | Catodo | GND |

![Circuito no Wokwi](imagens/circuito_wokwi.png)

## Montagem física prevista

![Diagrama de montagem do protótipo físico](imagens/montagem_fisica.png)

- Fonte de 5 V alimenta o ESP32 (pino VIN), o MQ-2 e o relé; GND comum entre todos.
- AOUT do MQ-2 → divisor resistivo → GPIO34.
- GPIO26 → conversor de nível → IN do relé.
- Fonte de 12 V → COM do relé; NO → (+) do exaustor; (−) do exaustor → GND da fonte de 12 V.

> Cuidado: nunca ligue o exaustor ou outra carga diretamente a um pino do ESP32. Use sempre o relé (ou um driver de motor).
