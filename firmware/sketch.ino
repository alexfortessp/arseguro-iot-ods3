/*
 * ArSeguro - Monitoramento de gases e fumaça com exaustão automática via MQTT
 * Alinhado ao ODS 3 (meta 3.9)
 * Plataforma: ESP32 DevKitC V4 (simulado no Wokwi)
 * Sensor:  MQ-2 (gases inflamáveis, monóxido de carbono e fumaça), saída AOUT no GPIO34
 * Atuador: exaustor acionado por módulo relé no GPIO26 (simulado por LED)
 * Broker:  broker.hivemq.com, porta 1883 (MQTT sobre TCP/IP)
 *
 * Biblioteca: PubSubClient (adicionada pelo Library Manager do Wokwi)
 * Autor: Alexandre Eliezer Fortes - Objetos Inteligentes Conectados (Mackenzie)
 */

#include <WiFi.h>
#include <PubSubClient.h>

// ===== Rede e broker =====
const char* WIFI_SSID  = "Wokwi-GUEST";        // rede virtual do simulador (sem senha)
const char* WIFI_SENHA = "";
const char* BROKER     = "broker.hivemq.com";
const int   PORTA      = 1883;
const char* CLIENT_ID  = "alex-ar-esp32";      // identificador fixo e único no broker

// ===== Tópicos MQTT =====
const char* TOPICO_NIVEL   = "alex/ar/nivel";             // publica: nível de gás em %
const char* TOPICO_ESTADO  = "alex/ar/exaustor/estado";   // publica: LIGADO / DESLIGADO (retida)
const char* TOPICO_COMANDO = "alex/ar/exaustor/comando";  // recebe: ON / OFF / AUTO
const char* TOPICO_TEMPO   = "alex/ar/medicao/sensor";    // publica: tempo sensor -> broker (ms)

// ===== Pinos =====
#define PINO_SENSOR  34    // AOUT do MQ-2; GPIO34 = ADC1 (o ADC2 não funciona com o Wi-Fi ligado)
#define PINO_RELE    26
#define RELE_LIGA    HIGH
#define RELE_DESLIGA LOW

// ===== Regras de controle =====
const int LIMITE_LIGAR    = 40;                 // % acima do ar limpo: liga o exaustor
const int LIMITE_DESLIGAR = 15;                 // % acima do ar limpo: desliga (histerese)
const unsigned long INTERVALO_LEITURA = 2000;   // ms: leitura e publicação a cada 2 s

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool modoAutomatico = true;
bool exaustorLigado = false;
int  leituraArLimpo = 0;                        // referência medida na calibração
unsigned long ultimaLeitura       = 0;
unsigned long ultimaTentativaMQTT = 0;

// ===== Medição de tempo de resposta (seção Resultados do artigo) =====
// O ESP32 também assina o próprio tópico de nível. O tempo entre a leitura do
// sensor e a chegada da mesma mensagem de volta pelo broker mede quanto o dado
// leva para ficar disponível aos assinantes da plataforma MQTT.
unsigned long instanteLeitura = 0;   // millis() no momento da leitura publicada
bool aguardandoEco = false;
int  numMedicaoSensor = 0;
unsigned long somaTemposSensor = 0;

// Mede o ar limpo ao ligar e usa o valor como referência (zero) do nível de gás.
// No sensor real, aguarde 20 a 30 s de pré-aquecimento antes de calibrar.
void calibrarSensor() {
  Serial.println("Calibrando o sensor em ar limpo...");
  long soma = 0;
  for (int i = 0; i < 20; i++) {
    soma += analogRead(PINO_SENSOR);
    delay(100);
  }
  leituraArLimpo = soma / 20;
  Serial.print("Referencia de ar limpo (A/D): ");
  Serial.println(leituraArLimpo);
}

// Converte a leitura em nível de gás: 0 % = ar limpo, 100 % = fim da escala do A/D
int calcularNivel(int leitura) {
  int faixa = max(1, 4095 - leituraArLimpo);
  int nivel = (long)(leitura - leituraArLimpo) * 100 / faixa;
  return constrain(nivel, 0, 100);
}

// Publica o estado atual do exaustor como mensagem retida
void publicarEstado() {
  if (mqtt.connected()) {
    mqtt.publish(TOPICO_ESTADO, exaustorLigado ? "LIGADO" : "DESLIGADO", true);
  }
}

// Liga ou desliga o exaustor; confirmar = true publica o estado mesmo sem mudança
void ligarExaustor(bool ligar, bool confirmar) {
  if (ligar != exaustorLigado) {
    exaustorLigado = ligar;
    digitalWrite(PINO_RELE, ligar ? RELE_LIGA : RELE_DESLIGA);
    Serial.println(ligar ? "Exaustor LIGADO" : "Exaustor DESLIGADO");
    publicarEstado();
  } else if (confirmar) {
    publicarEstado();
  }
}

// Trata o tópico de comando (ON / OFF / AUTO)
void tratarComando(String comando) {
  unsigned long chegada = micros();
  comando.trim();
  comando.toUpperCase();

  if (comando == "ON") {
    modoAutomatico = false;
    ligarExaustor(true, true);
  } else if (comando == "OFF") {
    modoAutomatico = false;
    ligarExaustor(false, true);
  } else if (comando == "AUTO") {
    modoAutomatico = true;
    publicarEstado();
  } else {
    Serial.print("Comando desconhecido: ");
    Serial.println(comando);
    return;
  }

  Serial.print("Comando recebido: ");
  Serial.print(comando);
  Serial.print(" | rele atualizado em ");
  Serial.print(micros() - chegada);
  Serial.println(" us apos a chegada");
}

// Trata a volta da própria leitura (eco) e calcula o tempo sensor -> broker
void tratarEcoDoNivel() {
  if (!aguardandoEco) return;
  aguardandoEco = false;

  unsigned long tempo = millis() - instanteLeitura;
  numMedicaoSensor++;
  somaTemposSensor += tempo;

  Serial.print("[TEMPO] Medida ");
  Serial.print(numMedicaoSensor);
  Serial.print(": sensor -> broker MQTT -> assinante = ");
  Serial.print(tempo);
  Serial.print(" ms | media = ");
  Serial.print(somaTemposSensor / numMedicaoSensor);
  Serial.println(" ms");

  String msg = String(numMedicaoSensor) + ";" + String(tempo);
  mqtt.publish(TOPICO_TEMPO, msg.c_str());
}

// Chamada quando chega uma mensagem em um tópico assinado
void aoReceberMensagem(char* topico, byte* payload, unsigned int tamanho) {
  String conteudo = "";
  for (unsigned int i = 0; i < tamanho; i++) conteudo += (char)payload[i];

  if (strcmp(topico, TOPICO_COMANDO) == 0) {
    tratarComando(conteudo);
  } else if (strcmp(topico, TOPICO_NIVEL) == 0) {
    tratarEcoDoNivel();
  }
}

// Tenta conectar ao broker no máximo a cada 5 s, sem travar o loop
void conectarMQTT() {
  if (millis() - ultimaTentativaMQTT < 5000) return;
  ultimaTentativaMQTT = millis();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Aguardando Wi-Fi...");
    return;
  }

  Serial.print("Conectando ao broker MQTT... ");
  // ID fixo + sessão persistente (último parâmetro = false):
  // se a conexão cair, o broker guarda os comandos e entrega na reconexão
  if (mqtt.connect(CLIENT_ID, NULL, NULL, NULL, 0, false, NULL, false)) {
    Serial.println("conectado!");
    mqtt.subscribe(TOPICO_COMANDO, 1);  // QoS 1: entrega garantida do comando
    mqtt.subscribe(TOPICO_NIVEL, 0);    // eco da leitura, usado na medição de tempo
    publicarEstado();
  } else {
    Serial.print("falhou, codigo ");
    Serial.println(mqtt.state());
  }
}

void setup() {
  digitalWrite(PINO_RELE, RELE_DESLIGA);  // garante o exaustor desligado desde o início
  pinMode(PINO_RELE, OUTPUT);

  Serial.begin(115200);
  Serial.println("\nArSeguro - monitor de gases iniciado");
  calibrarSensor();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_SENHA, 6);  // canal 6 acelera a conexão no Wokwi

  mqtt.setServer(BROKER, PORTA);
  mqtt.setCallback(aoReceberMensagem);
}

void loop() {
  if (!mqtt.connected()) conectarMQTT();
  mqtt.loop();

  if (millis() - ultimaLeitura >= INTERVALO_LEITURA) {
    ultimaLeitura = millis();
    unsigned long agora = millis();            // instante da detecção
    int leitura = analogRead(PINO_SENSOR);     // 0 a 4095 (A/D de 12 bits)
    int nivel = calcularNivel(leitura);

    Serial.print("Leitura A/D: ");
    Serial.print(leitura);
    Serial.print(" | Nivel de gas: ");
    Serial.print(nivel);
    Serial.print(" % | modo: ");
    Serial.println(modoAutomatico ? "AUTO" : "MANUAL");

    if (mqtt.connected()) {
      instanteLeitura = agora;
      aguardandoEco = true;
      mqtt.publish(TOPICO_NIVEL, String(nivel).c_str());
    }

    // Controle automático: roda no próprio ESP32, funciona mesmo sem internet
    if (modoAutomatico) {
      if (nivel >= LIMITE_LIGAR) {
        ligarExaustor(true, false);
      } else if (nivel <= LIMITE_DESLIGAR) {
        ligarExaustor(false, false);
      }
    }
  }
}
