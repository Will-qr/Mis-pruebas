#include <Arduino.h>

/*** ---- FASES DE LEDS (tus pines) ---- ***/
const uint8_t LEDS_ALL[]  = {13, 12, 11, 10, 9};
const uint8_t LEDS_RED[]  = {13, 10};   // rojos (15 s)
const uint8_t LEDS_BLUE[] = {12};       // azul  (30 s)
const uint8_t LEDS_YEL[]  = {11, 9};    // amarillos (10 s)

const uint8_t N_ALL  = sizeof(LEDS_ALL)  / sizeof(LEDS_ALL[0]);
const uint8_t N_RED  = sizeof(LEDS_RED)  / sizeof(LEDS_RED[0]);
const uint8_t N_BLUE = sizeof(LEDS_BLUE) / sizeof(LEDS_BLUE[0]);
const uint8_t N_YEL  = sizeof(LEDS_YEL)  / sizeof(LEDS_YEL[0]);

const unsigned long T_RED  = 15000UL;   // 15 s
const unsigned long T_BLUE = 30000UL;   // 30 s
const unsigned long T_YEL  = 10000UL;   // 10 s

enum Phase { REDS, BLUE, YELLOWS };
Phase phase = REDS;
unsigned long lastChange = 0;

/*** ---- DISPLAY 7-SEG 4D (5461AS, CÁTODO COMÚN) ---- ***/
// Usaremos SOLO los 2 dígitos de la derecha: decenas y unidades

// Segmentos a,b,c,d,e,f,g,dp -> GPIO (tus pines)
const uint8_t SEG_PINS[8] = {3, 8, 7, 6, 5, 4, 15, 16};
// Dígitos usados: derecha -> decenas (D3) y unidades (D4)
const uint8_t DIG_PINS[2] = {18, 17};   // 0=decenas, 1=unidades

// Directo al ESP32-S3 (sin ULN2003): dígitos activos en LOW
const bool DIG_ACTIVE_LOW = true;

// Mapa de 0..9 para a,b,c,d,e,f,g (1 = segmento ON)
const uint8_t NUMS[10][7] = {
  {1,1,1,1,1,1,0}, //0
  {0,1,1,0,0,0,0}, //1
  {1,1,0,1,1,0,1}, //2
  {1,1,1,1,0,0,1}, //3
  {0,1,1,0,0,1,1}, //4
  {1,0,1,1,0,1,1}, //5
  {1,0,1,1,1,1,1}, //6
  {1,1,1,0,0,0,0}, //7
  {1,1,1,1,1,1,1}, //8
  {1,1,1,1,0,1,1}  //9
};

uint8_t dispDec = 0, dispUni = 0; // valores a mostrar (0..9)
uint8_t muxDigit = 0;             // 0=decenas, 1=unidades
unsigned long lastMux = 0;
const unsigned long MUX_MS = 2;   // ~250 Hz por dígito

// ---------------- Utilidades LEDs ----------------
void ledsAllLOW()        { for (uint8_t i=0;i<N_ALL;i++) digitalWrite(LEDS_ALL[i], LOW); }
void ledsOn(const uint8_t *pins, uint8_t n) { for (uint8_t i=0;i<n;i++) digitalWrite(pins[i], HIGH); }

unsigned long phaseMs(Phase p){
  switch (p){
    case REDS:    return T_RED;
    case BLUE:    return T_BLUE;
    case YELLOWS: return T_YEL;
  }
  return 0;
}
void applyPhase(Phase p){
  ledsAllLOW();
  if (p==REDS)      ledsOn(LEDS_RED,  N_RED);
  else if (p==BLUE) ledsOn(LEDS_BLUE, N_BLUE);
  else              ledsOn(LEDS_YEL,  N_YEL);
}

// ---------------- Utilidades display ----------------
inline void enableDigit(uint8_t d, bool on){
  // activo en LOW: LOW = encendido, HIGH = apagado
  digitalWrite(DIG_PINS[d], (on ? LOW : HIGH));
}

inline void segmentsAllOff(){
  // cátodo común: LOW = segmento apagado, HIGH = encendido
  for (uint8_t i=0;i<8;i++) digitalWrite(SEG_PINS[i], LOW); // dp incluido
}

inline void writeDigitPattern(uint8_t val, bool dp=false){
  // escribe a..g
  if (val <= 9){
    for (uint8_t s=0;s<7;s++){
      digitalWrite(SEG_PINS[s], NUMS[val][s] ? HIGH : LOW);
    }
  } else {
    for (uint8_t s=0;s<7;s++){
      digitalWrite(SEG_PINS[s], LOW);
    }
  }
  // punto decimal (no usado)
  digitalWrite(SEG_PINS[7], dp ? HIGH : LOW);
}

void setTwoDigits(uint8_t n){
  if (n > 99) n = 99;
  dispDec = n / 10;
  dispUni = n % 10;
}

void refreshDisplay2(){
  unsigned long now = millis();
  if (now - lastMux < MUX_MS) return;
  lastMux = now;

  // apaga ambos dígitos antes de cambiar segmentos
  enableDigit(0, false);
  enableDigit(1, false);

  // escribe el patrón del dígito seleccionado
  uint8_t val = (muxDigit == 0) ? dispDec : dispUni;
  writeDigitPattern(val, false);

  // enciende el dígito correspondiente
  enableDigit(muxDigit, true);

  // siguiente dígito
  muxDigit ^= 1;
}

// ---------------- Setup / Loop ----------------
void setup(){
  // LEDs
  for (uint8_t i=0;i<N_ALL;i++){
    pinMode(LEDS_ALL[i], OUTPUT);
    digitalWrite(LEDS_ALL[i], LOW);
  }

  // Segmentos
  for (uint8_t i=0;i<8;i++){
    pinMode(SEG_PINS[i], OUTPUT);
    digitalWrite(SEG_PINS[i], LOW); // apagados
  }

  // Dígitos (solo 2 de la derecha)
  for (uint8_t d=0; d<2; d++){
    pinMode(DIG_PINS[d], OUTPUT);
    enableDigit(d, false); // apagados
  }

  // Estado inicial
  phase = REDS;
  applyPhase(phase);
  lastChange = millis();

  Serial.begin(115200);
  Serial.println("ESP32-S3 + 5461AS (2 dígitos derecha) listo.");
}

void loop(){
  unsigned long now = millis();

  // Cambio de fase
  if (now - lastChange >= phaseMs(phase)){
    if (phase==REDS)      phase = BLUE;
    else if (phase==BLUE) phase = YELLOWS;
    else                  phase = REDS;

    applyPhase(phase);
    lastChange = now;

    Serial.print("Cambio de fase -> ");
    Serial.println(phase==REDS? "ROJOS (13,10)" : phase==BLUE? "AZUL (12)" : "AMARILLOS (11,9)");
  }

  // Segundos restantes (ceil) 20/10/5 → ... → 0
  unsigned long remainMs = phaseMs(phase) - (now - lastChange);
  uint16_t remainS = (remainMs + 999UL) / 1000UL;
  if (remainS > 99) remainS = 99;

  setTwoDigits((uint8_t)remainS);
  refreshDisplay2();

  // (Opcional) log cada 1 s
  static unsigned long lastPrint = 0;
  if (now - lastPrint >= 1000UL){
    Serial.print("Fase: ");
    Serial.print(phase==REDS? "ROJO" : phase==BLUE? "AZUL" : "AMARILLO");
    Serial.print(" | quedan ");
    Serial.print(remainS);
    Serial.println(" s");
    lastPrint = now;
  }
}
