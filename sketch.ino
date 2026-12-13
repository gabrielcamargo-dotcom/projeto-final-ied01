
// =================================================
// UTFPR - SISTEMAS MICROCONTROLADOS
// PROJETO FINAL
// Rele Digital de Protecao com ESP32
// Funcoes ANSI: 50, 51, 86 e 52
// Comunicacao MQTT e Supervisao via Node-RED
// =================================================

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <PubSubClient.h>

// =================================================
// CONFIGURACAO DO DISPLAY OLED
// =================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET
);

bool oledOK = false;

// =================================================
// DEFINICAO DOS GPIOs
// =================================================

const int PIN_ADC = 34;
const int LED_NORMAL = 25;
const int LED_PICKUP = 26;
const int LED_TRIP = 27;
const int BTN_RESET = 18;

// =================================================
// AJUSTES DE PROTECAO
// =================================================

const float CORRENTE_MAX = 300.0;
const float PICKUP_51 = 120.0;
const float PICKUP_50 = 200.0;
const unsigned long TEMPO_51 = 3000;

// Variaveis de medicao
int valorADC = 0;
float corrente = 0.0;

// Estados do rele
bool partida51 = false;
bool bloqueio86 = false;
bool disjuntor52 = true;

String funcaoAtuada = "";
String estado = "NORMAL";

// Controle de tempo
unsigned long inicio51 = 0;
unsigned long ultimoDisplay = 0;
unsigned long ultimoSerial = 0;

// Controle do botao
bool botaoAnterior = HIGH;

// =================================================
// CONFIGURACAO WIFI E MQTT
// =================================================

const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqttServer = "broker.emqx.io";
const int mqttPort = 1883;

const char* topicoMedicao =
  "utfpr/gvc/ied01/telemetria";

const char* topicoEvento =
  "utfpr/gvc/ied01/eventos";

WiFiClient espClient;
PubSubClient mqtt(espClient);

unsigned long ultimoMQTT = 0;
unsigned long ultimaTentativa = 0;

// =================================================
// REGISTRO DE EVENTOS
// =================================================

void registrarEvento(String evento) {

  Serial.print("[");
  Serial.print(millis() / 1000.0, 2);
  Serial.print(" s] ");

  Serial.print(evento);
  Serial.print(" | Corrente: ");
  Serial.print(corrente, 1);
  Serial.println(" A");

  // Envia evento ao Node-RED
  if (mqtt.connected()) {

    char mensagem[256];

    snprintf(
      mensagem,
      sizeof(mensagem),
      "{\"evento\":\"%s\",\"corrente\":%.1f}",
      evento.c_str(),
      corrente
    );

    mqtt.publish(topicoEvento, mensagem);
  }
}

// =================================================
// ATUACAO DA PROTECAO
// =================================================

void atuarProtecao(String funcao) {

  bloqueio86 = true;
  disjuntor52 = false;
  partida51 = false;

  funcaoAtuada = funcao;
  estado = "TRIP " + funcao;

  registrarEvento(estado);
  registrarEvento("BLOQUEIO 86 ATIVO");
  registrarEvento("ABERTURA DISJUNTOR 52");
}

// =================================================
// RESET DO RELE
// =================================================

void resetProtecao() {

  if (bloqueio86 && corrente < PICKUP_51) {

    bloqueio86 = false;
    disjuntor52 = true;
    partida51 = false;

    funcaoAtuada = "";
    estado = "NORMAL";

    registrarEvento("RESET 86");
    registrarEvento("FECHAMENTO SIMULADO 52");

  } else if (bloqueio86) {

    registrarEvento(
      "RESET NEGADO - SOBRECORRENTE"
    );
  }
}

// =================================================
// LOGICA DE PROTECAO 50/51
// =================================================

void verificarProtecao() {

  // Mantem o trip enquanto houver bloqueio
  if (bloqueio86) {
    return;
  }

  // Funcao 50 - Sobrecorrente instantanea
  if (corrente >= PICKUP_50) {

    atuarProtecao("50");
    return;
  }

  // Funcao 51 - Sobrecorrente temporizada
  if (corrente >= PICKUP_51) {

    if (!partida51) {

      partida51 = true;
      inicio51 = millis();

      estado = "PICKUP 51";

      registrarEvento("PARTIDA 51");
    }

    if (millis() - inicio51 >= TEMPO_51) {

      atuarProtecao("51");
    }

  } else {

    if (partida51) {

      registrarEvento("RETORNO 51");
    }

    partida51 = false;
    estado = "NORMAL";
  }
}

// =================================================
// SINALIZACAO DOS LEDS
// =================================================

void atualizarLEDs() {

  digitalWrite(
    LED_NORMAL,
    !bloqueio86 && !partida51
  );

  digitalWrite(
    LED_PICKUP,
    partida51 && !bloqueio86
  );

  digitalWrite(
    LED_TRIP,
    bloqueio86
  );
}

// =================================================
// ATUALIZACAO DO DISPLAY OLED
// =================================================

void atualizarDisplay() {

  if (!oledOK) {
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Cabecalho
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("IED-01 | 50/51/86");

  display.drawLine(
    0, 10, 127, 10, SSD1306_WHITE
  );

  // Corrente medida
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(corrente, 1);
  display.print(" A");

  // Estado da protecao
  display.setTextSize(1);
  display.setCursor(0, 35);
  display.print("STATUS: ");
  display.print(estado);

  // Estado do disjuntor
  display.setCursor(0, 46);
  display.print("52: ");
  display.print(
    disjuntor52 ? "FECHADO" : "ABERTO"
  );

  // Bloqueio ou temporizacao
  display.setCursor(0, 56);

  if (partida51 && !bloqueio86) {

    float tempoDecorrido =
      (millis() - inicio51) / 1000.0;

    display.print("T51: ");
    display.print(tempoDecorrido, 1);
    display.print("/3.0 s");

  } else {

    display.print("86: ");
    display.print(
      bloqueio86 ? "BLOQUEADO" : "LIBERADO"
    );
  }

  display.display();
}

// =================================================
// COMUNICACAO MQTT
// =================================================

void comunicarMQTT() {

  // Verifica a conexao Wi-Fi
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  // Verifica a conexao com o broker
  if (!mqtt.connected()) {

    // Tenta reconectar a cada 5 segundos
    if (millis() - ultimaTentativa >= 5000) {

      ultimaTentativa = millis();

      Serial.println("Conectando MQTT...");

      if (mqtt.connect("UTFPR-GVC-IED01")) {

        Serial.println("MQTT CONECTADO");

        registrarEvento(
          "COMUNICACAO ESTABELECIDA"
        );

      } else {

        Serial.print("Falha MQTT. Codigo: ");
        Serial.println(mqtt.state());
      }
    }

    return;
  }

  mqtt.loop();

  // Publica medicoes a cada segundo
  if (millis() - ultimoMQTT >= 1000) {

    ultimoMQTT = millis();

    char mensagem[256];

    snprintf(
      mensagem,
      sizeof(mensagem),
      "{\"corrente\":%.1f,"
      "\"estado\":\"%s\","
      "\"disjuntor52\":%s,"
      "\"bloqueio86\":%s}",
      corrente,
      estado.c_str(),
      disjuntor52 ? "true" : "false",
      bloqueio86 ? "true" : "false"
    );

    mqtt.publish(topicoMedicao, mensagem);
  }
}

// =================================================
// CONFIGURACAO INICIAL
// =================================================

void setup() {

  Serial.begin(115200);

  // Configuracao dos GPIOs
  pinMode(PIN_ADC, INPUT);

  pinMode(LED_NORMAL, OUTPUT);
  pinMode(LED_PICKUP, OUTPUT);
  pinMode(LED_TRIP, OUTPUT);

  pinMode(BTN_RESET, INPUT_PULLUP);

  // Configuracao do ADC
  analogReadResolution(12);

  // Inicializacao I2C
  Wire.begin(21, 22);

  // Inicializacao do OLED
  oledOK = display.begin(
    SSD1306_SWITCHCAPVCC, 0x3C
  );

  if (!oledOK) {

    Serial.println(
      "ERRO AO INICIALIZAR OLED"
    );

  } else {

    display.clearDisplay();
    display.display();
  }

  Serial.println("==========================");
  Serial.println("IED-01 - RELE DIGITAL");
  Serial.println("PROTECAO 50/51/86");
  Serial.println("==========================");

  registrarEvento("SISTEMA INICIALIZADO");

  // Inicializacao do Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password, 6);
  WiFi.setAutoReconnect(true);

  Serial.println("Iniciando Wi-Fi...");

  // Configuracao do broker MQTT
  mqtt.setServer(mqttServer, mqttPort);
  mqtt.setSocketTimeout(1);
  mqtt.setBufferSize(512);
}

// =================================================
// LOOP PRINCIPAL
// =================================================

void loop() {

  unsigned long agora = millis();

  // Medicao da corrente pelo ADC
  valorADC = analogRead(PIN_ADC);

  corrente =
    (valorADC / 4095.0) * CORRENTE_MAX;

  // Executa a logica de protecao
  verificarProtecao();

  // Detecta pressionamento do botao
  bool botaoAtual = digitalRead(BTN_RESET);

  if (botaoAnterior == HIGH &&
      botaoAtual == LOW) {

    resetProtecao();
  }

  botaoAnterior = botaoAtual;

  // Atualiza os LEDs
  atualizarLEDs();

  // Atualiza OLED a cada 200 ms
  if (agora - ultimoDisplay >= 200) {

    ultimoDisplay = agora;
    atualizarDisplay();
  }

  // Monitor serial a cada segundo
  if (agora - ultimoSerial >= 1000) {

    ultimoSerial = agora;

    Serial.print("Corrente: ");
    Serial.print(corrente, 1);

    Serial.print(" A | Estado: ");
    Serial.print(estado);

    Serial.print(" | 52: ");
    Serial.print(
      disjuntor52 ? "FECHADO" : "ABERTO"
    );

    Serial.print(" | 86: ");
    Serial.print(
      bloqueio86 ? "ATIVO" : "INATIVO"
    );

    Serial.print(" | WiFi: ");
    Serial.print(
      WiFi.status() == WL_CONNECTED
      ? "ONLINE" : "OFFLINE"
    );

    Serial.print(" | MQTT: ");
    Serial.println(
      mqtt.connected()
      ? "ONLINE" : "OFFLINE"
    );
  }

  // Comunicacao com o supervisório
  comunicarMQTT();
}
