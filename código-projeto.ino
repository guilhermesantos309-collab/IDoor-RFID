
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =============================================
// DEFINICAO DOS PINOS
// =============================================

#define RST_PIN 9
#define SS_PIN 10

#define LED_VERDE_PIN 7
#define LED_VERMELHO_PIN 6

#define SERVO_PIN 3
#define BUZZER_PIN 4

// =============================================
// INSTANCIAS DOS COMPONENTES
// =============================================

MFRC522 mfrc522(SS_PIN, RST_PIN);
Servo meuServo;
LiquidCrystal_I2C lcd(0x27, 16, 2);

// =============================================
// CARTOES AUTORIZADOS
// =============================================

struct Cartao {
  byte uid[10];
  byte tamanho;
};

Cartao cartoesAutorizados[] = {

  {{0x11, 0x22, 0x33, 0x44}, 4},
  {{0x15, 0x79, 0x13, 0x62, 0x94}, 5},
  {{0x15, 0x84, 0x82, 0x63, 0x58}, 5},
  {{0x15, 0x79, 0x74, 0x01, 0x34}, 5},
  {{0x15, 0x81, 0x07, 0x46, 0x30}, 5},
  {{0x15, 0x79, 0x46, 0x88, 0x22}, 5}

};

const byte quantidadeCartoes =
  sizeof(cartoesAutorizados) / sizeof(cartoesAutorizados[0]);

// =============================================
// MAQUINA DE ESTADOS
// =============================================

enum Estados {
  ESTADO_AGUARDANDO,
  ESTADO_AUTORIZADO,
  ESTADO_NEGADO,
  ESTADO_BLOQUEADO
};

Estados estadoAtual = ESTADO_AGUARDANDO;

// =============================================
// TEMPORIZACAO
// =============================================

unsigned long tempoAnterior = 0;

const unsigned long tempoAberto = 3000;
const unsigned long tempoNegado = 2000;
const unsigned long tempoBloqueio = 5000;

// =============================================
// TENTATIVAS INVALIDAS
// =============================================

int tentativasInvalidas = 0;
const int maxTentativas = 3;

// =============================================
// BUZZER
// =============================================

void buzzerSucesso() {
  tone(BUZZER_PIN, 1500, 200);
}

void buzzerErro() {
  tone(BUZZER_PIN, 1000, 200);
}

void buzzerBloqueio() {

  for (int i = 0; i < 3; i++) {
    tone(BUZZER_PIN, 1500, 150);
    delay(250);
  }

}

// =============================================
// LCD
// =============================================

void lcdInicial() {

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Sistema iniciado");

  lcd.setCursor(0, 1);
  lcd.print("Aproxime cartao");

}

void lcdAutorizado() {

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("ACESSO LIBERADO");

  lcd.setCursor(0, 1);
  lcd.print("Bem-vindo!");

}

void lcdNegado() {

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("ACESSO NEGADO!");

  lcd.setCursor(0, 1);
  lcd.print("Cartao invalido");

}

void lcdBloqueado(int segundosRestantes) {

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SISTEMA TRAVADO");

  lcd.setCursor(0, 1);
  lcd.print("Aguarde ");
  lcd.print(segundosRestantes);
  lcd.print(" seg");

}

// =============================================
// MOSTRAR UID
// =============================================

void mostrarUID() {

  Serial.print("UID do cartao: ");

  for (byte i = 0; i < mfrc522.uid.size; i++) {

    if (mfrc522.uid.uidByte[i] < 0x10) {
      Serial.print("0");
    }

    Serial.print(mfrc522.uid.uidByte[i], HEX);
    Serial.print(" ");

  }

  Serial.println();

}

// =============================================
// COMPARAR UID
// =============================================

bool compararUID(byte *uidLido, byte tamanhoLido) {

  for (byte c = 0; c < quantidadeCartoes; c++) {

    if (tamanhoLido != cartoesAutorizados[c].tamanho) {
      continue;
    }

    bool encontrado = true;

    for (byte i = 0; i < tamanhoLido; i++) {

      if (uidLido[i] != cartoesAutorizados[c].uid[i]) {
        encontrado = false;
        break;
      }

    }

    if (encontrado) {
      return true;
    }

  }

  return false;

}

// =============================================
// CONFIGURACAO INICIAL
// =============================================

void setup() {

  Serial.begin(9600);

  SPI.begin();
  mfrc522.PCD_Init();

  lcd.init();
  lcd.backlight();

  pinMode(LED_VERDE_PIN, OUTPUT);
  pinMode(LED_VERMELHO_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  meuServo.attach(SERVO_PIN);
  meuServo.write(0);

  digitalWrite(LED_VERDE_PIN, LOW);
  digitalWrite(LED_VERMELHO_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  lcdInicial();

  Serial.println("=========================================");
  Serial.println(" SISTEMA DE CONTROLE DE ACESSO INICIADO ");
  Serial.println("=========================================");

  Serial.print("Cartoes cadastrados: ");
  Serial.println(quantidadeCartoes);

  Serial.println("Aproxime seu cartao RFID...");
  Serial.println("=========================================");

  delay(2000);

  lcdInicial();

}

// =============================================
// LOOP PRINCIPAL
// =============================================

void loop() {

  unsigned long tempoAtual = millis();

  // Declarada aqui para ser acessivel em todos os estados
  static int ultimoSegundoExibido = -1;

  switch (estadoAtual) {

    // =========================================
    // AGUARDANDO CARTAO
    // =========================================

    case ESTADO_AGUARDANDO:

      digitalWrite(LED_VERDE_PIN, LOW);
      digitalWrite(LED_VERMELHO_PIN, LOW);

      if (
        mfrc522.PICC_IsNewCardPresent() &&
        mfrc522.PICC_ReadCardSerial()
      ) {

        mostrarUID();

        if (
          compararUID(
            mfrc522.uid.uidByte,
            mfrc522.uid.size
          )
        ) {

          Serial.println("[AUTORIZADO] Acesso liberado!");

          tentativasInvalidas = 0;

          meuServo.write(90);
          digitalWrite(LED_VERDE_PIN, HIGH);

          buzzerSucesso();
          lcdAutorizado();

          tempoAnterior = tempoAtual;

          estadoAtual = ESTADO_AUTORIZADO;

        } else {

          Serial.println("[NEGADO] Cartao nao cadastrado!");

          buzzerErro();
          lcdNegado();

          digitalWrite(LED_VERMELHO_PIN, HIGH);

          tentativasInvalidas++;

          tempoAnterior = tempoAtual;

          if (tentativasInvalidas >= maxTentativas) {

            Serial.println("[SEGURANCA] Sistema bloqueado!");

            lcdBloqueado(5);
            buzzerBloqueio();

            ultimoSegundoExibido = 5;

            // Reinicia a contagem apos os bips
            tempoAnterior = millis();

            estadoAtual = ESTADO_BLOQUEADO;

          } else {

            estadoAtual = ESTADO_NEGADO;

          }

        }

        mfrc522.PICC_HaltA();
        mfrc522.PCD_StopCrypto1();

      }

      break;

    // =========================================
    // ACESSO AUTORIZADO
    // =========================================

    case ESTADO_AUTORIZADO:

      if (tempoAtual - tempoAnterior >= tempoAberto) {

        meuServo.write(0);

        digitalWrite(LED_VERDE_PIN, LOW);

        estadoAtual = ESTADO_AGUARDANDO;

        Serial.println("[INFO] Porta fechada.");
        Serial.println("Aguardando proximo cartao...");

        lcdInicial();

      }

      break;

    // =========================================
    // ACESSO NEGADO
    // =========================================

    case ESTADO_NEGADO:

      if (tempoAtual - tempoAnterior >= tempoNegado) {

        digitalWrite(LED_VERMELHO_PIN, LOW);

        estadoAtual = ESTADO_AGUARDANDO;

        Serial.println("[INFO] Aguardando proximo cartao...");

        lcdInicial();

      }

      break;

    // =========================================
    // SISTEMA BLOQUEADO
    // =========================================

    case ESTADO_BLOQUEADO: {

      digitalWrite(
        LED_VERMELHO_PIN,
        (tempoAtual / 500) % 2
      );

      unsigned long tempoDecorrido =
        tempoAtual - tempoAnterior;

      if (tempoDecorrido < tempoBloqueio) {

        int segundosRestantes =
          (tempoBloqueio - tempoDecorrido + 999) / 1000;

        if (segundosRestantes != ultimoSegundoExibido) {

          lcdBloqueado(segundosRestantes);

          ultimoSegundoExibido = segundosRestantes;

        }

      } else {

        digitalWrite(LED_VERMELHO_PIN, LOW);

        tentativasInvalidas = 0;

        ultimoSegundoExibido = -1;

        estadoAtual = ESTADO_AGUARDANDO;

        Serial.println("[INFO] Bloqueio encerrado.");
        Serial.println("Sistema normalizado.");

        lcdInicial();

      }

      break;
    }

  }

}
