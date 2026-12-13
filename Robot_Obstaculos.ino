#include <Servo.h>
Servo myservo;

// ============ TUS CONEXIONES EXACTAS ============
#define ENA 6       // Motor Izquierdo PWM
#define IN1 8       // Motor Izquierdo IN1
#define IN2 10      // Motor Izquierdo IN2
#define ENB 5       // Motor Derecho PWM
#define IN3 13      // Motor Derecho IN3
#define IN4 12      // Motor Derecho IN4
#define TRIG 2      // Trig ultrasónico
#define ECHO 3      // Echo ultrasónico
#define SERVO_PIN 7 // Servo 360°

// ============ INVERSIÓN POR POLARIDAD ============
const bool INVERTIR_IZQ = true;
const bool INVERTIR_DER = false;

// ============ RANGO DE VISIÓN REDUCIDO (cm) ============
const int DIST_MAX_VISION = 100; // Rango máximo útil (ignora cosas más lejanas)
const int DIST_PRECAUCION = 40;  // Desde 40 cm baja un poco la velocidad
const int DIST_OBSTACULO  = 28;  // Frena, retrocede un poco y escanea a <= 28 cm
const int DIST_CRITICA    = 15;  // Si está muy pegado, retrocede un poco más
const int DIST_CAMINO_OK  = 34;  // Mínimo cómodo para considerar ruta despejada

// ============ VELOCIDADES ============
const int VEL_ARRANQUE  = 160; // Pulso breve al iniciar desde quieto
const int VEL_IZQ       = 120; // Crucero lento-medio
const int VEL_DER       = 120;
const int VEL_LENTA     = 112; // Acercamiento suave entre 28 y 40 cm
const int VEL_RETROCESO = 125; // Retroceso suave para analizar
const int VEL_RESCATE   = 165; // Retroceso con más fuerza si se atascan llantas
const int VEL_GIRO      = 138; // Giro firme y preciso en baldosa

// ============ TIEMPOS DE GIRO CHASIS AMPLIOS (ms) ============
// Escalados desde los ~35° anteriores para lograr ~50°, ~95° y ~180° reales
const int TIEMPO_GIRO_45  = 350;
const int TIEMPO_GIRO_90  = 600;
const int TIEMPO_GIRO_180 = 1150;

// ============ SERVO 360° -> BARRIDO REAL DE 180° ============
// Escalado para pasar de ~35° por lado a ~90° por lado (180° totales)
const int SERVO_STOP_US = 1500;
const int SERVO_DER_US  = 1300;
const int SERVO_IZQ_US  = 1700;

const int T_45_DER = 195; // 0 -> +45  y  +45 -> +90
const int T_45_IZQ = 195; // 0 -> -45  y  -45 -> -90
const int T_90_DER = 350; // -90 -> 0
const int T_90_IZQ = 350; // +90 -> 0

// ============ ANTI-ATASCO Y VIGILANTE DE LLANTAS ============
const unsigned long TIEMPO_AVANCE_REAL      = 900;
const unsigned long TIEMPO_MAX_SIN_PROGRESO = 2200;
const int TOLERANCIA_PROGRESO               = 4;
const int MAX_INTENTOS_ZONA                 = 3;

// ============ ESTADO GLOBAL ============
int anguloServo = 0;       // -90 .. -45 .. 0 .. +45 .. +90
int ultimaDecision = 0;    // 1 = derecha, -1 = izquierda
int ultimaDistFrente = DIST_MAX_VISION;
bool avanzando = false;
unsigned long inicioAvanceMs = 0;
int intentosEnZona = 0;

int distRefAtasco = DIST_MAX_VISION;
unsigned long tiempoRefAtasco = 0;

// ============ CONTROL SERVO 360° (CANDADO 180°) ============
void moverServoPaso(int velocidadUs, int tiempoMs) {
  myservo.attach(SERVO_PIN);
  myservo.writeMicroseconds(velocidadUs);
  delay(tiempoMs);
  myservo.writeMicroseconds(SERVO_STOP_US);
  delay(85);
  myservo.detach();
}

void servoIrA(int objetivo) {
  objetivo = constrain(objetivo, -90, 90);
  objetivo = ((objetivo >= 0) ? (objetivo + 22) : (objetivo - 22)) / 45 * 45;

  int delta = objetivo - anguloServo;
  if (delta == 0) return;

  if (delta == 45)       moverServoPaso(SERVO_DER_US, T_45_DER);
  else if (delta == -45) moverServoPaso(SERVO_IZQ_US, T_45_IZQ);
  else if (delta == 90)  moverServoPaso(SERVO_DER_US, T_90_DER);
  else if (delta == -90) moverServoPaso(SERVO_IZQ_US, T_90_IZQ);
  else {
    int paso = (delta > 0) ? 45 : -45;
    int iter = abs(delta) / 45;
    for (int i = 0; i < iter; i++) {
      moverServoPaso((paso > 0) ? SERVO_DER_US : SERVO_IZQ_US,
                     (paso > 0) ? T_45_DER : T_45_IZQ);
    }
  }
  anguloServo = objetivo;
}

void servoACentro() {
  servoIrA(0);
}

// ============ CONTROL DE MOTORES ============
void motorIzq(int v) {
  v = constrain(v, -255, 255);
  if (INVERTIR_IZQ) v = -v;
  digitalWrite(IN1, (v > 0) ? HIGH : LOW);
  digitalWrite(IN2, (v < 0) ? HIGH : LOW);
  analogWrite(ENA, abs(v));
}

void motorDer(int v) {
  v = constrain(v, -255, 255);
  if (INVERTIR_DER) v = -v;
  digitalWrite(IN3, (v > 0) ? HIGH : LOW);
  digitalWrite(IN4, (v < 0) ? HIGH : LOW);
  analogWrite(ENB, abs(v));
}

void moveForwardCar(int velI, int velD) {
  if (!avanzando) {
    motorIzq(VEL_ARRANQUE);
    motorDer(VEL_ARRANQUE);
    delay(28);
    inicioAvanceMs = millis();
  }
  motorIzq(velI);
  motorDer(velD);
  avanzando = true;
}

void stopCar() {
  if (avanzando) {
    motorIzq(-125);
    motorDer(-125);
    delay(25);
  }
  motorIzq(0);
  motorDer(0);
  avanzando = false;
}

void moveBackwardVel(int vel, int ms) {
  motorIzq(-VEL_ARRANQUE);
  motorDer(-VEL_ARRANQUE);
  delay(25);
  motorIzq(-vel);
  motorDer(-vel);
  delay(max(ms - 25, 0));
  motorIzq(0);
  motorDer(0);
  avanzando = false;
  delay(110);
  ultimaDistFrente = DIST_MAX_VISION;
}

void turnRightCar(int ms) {
  motorIzq(VEL_ARRANQUE);
  motorDer(-VEL_ARRANQUE);
  delay(25);
  motorIzq(VEL_GIRO);
  motorDer(-VEL_GIRO);
  delay(max(ms - 25, 0));
  motorIzq(0);
  motorDer(0);
  avanzando = false;
  delay(140);
  ultimaDecision = 1;
  ultimaDistFrente = DIST_MAX_VISION;
}

void turnLeftCar(int ms) {
  motorIzq(-VEL_ARRANQUE);
  motorDer(VEL_ARRANQUE);
  delay(25);
  motorIzq(-VEL_GIRO);
  motorDer(VEL_GIRO);
  delay(max(ms - 25, 0));
  motorIzq(0);
  motorDer(0);
  avanzando = false;
  delay(140);
  ultimaDecision = -1;
  ultimaDistFrente = DIST_MAX_VISION;
}

// ============ SENSOR ULTRASÓNICO (RANGO CORTO LIMPIO) ============
int medirUnaVez(bool esFrontal) {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  long duration = pulseIn(ECHO, HIGH, 7500); // ~127 cm máx (ignora paredes muy lejanas)
  if (duration == 0) {
    if (esFrontal && ultimaDistFrente < 16) return 4;
    return DIST_MAX_VISION;
  }
  if (duration < 120) return 3;
  return min((int)(duration * 0.034f / 2.0f), DIST_MAX_VISION);
}

int medirMediana3(bool esFrontal) {
  int a = medirUnaVez(esFrontal); delay(25);
  int b = medirUnaVez(esFrontal); delay(25);
  int c = medirUnaVez(esFrontal);

  if (a > b) { int t = a; a = b; b = t; }
  if (b > c) { int t = b; b = c; c = t; }
  if (a > b) { int t = a; a = b; b = t; }
  return b;
}

// ============ ESCÁNER COMPLETO 180° (5 ZONAS) ============
void escanear180(int &dIzq90, int &dIzq45, int &dDer45, int &dDer90) {
  servoIrA(45);
  delay(70);
  dDer45 = medirMediana3(false);

  servoIrA(90);
  delay(70);
  dDer90 = medirMediana3(false);

  servoIrA(0);
  delay(55);

  servoIrA(-45);
  delay(70);
  dIzq45 = medirMediana3(false);

  servoIrA(-90);
  delay(70);
  dIzq90 = medirMediana3(false);

  servoACentro();
  delay(60);
}

// ============ ESCAPE DE LUGAR SIN SALIDA ============
void escaparSinSalida(int sumaDer, int sumaIzq) {
  Serial.println("SIN SALIDA -> Retroceder + Giro 180° y re-analizar");
  moveBackwardVel(VEL_RETROCESO, 240);

  if (sumaDer > sumaIzq || (sumaDer == sumaIzq && ultimaDecision <= 0)) {
    turnRightCar(TIEMPO_GIRO_180);
  } else {
    turnLeftCar(TIEMPO_GIRO_180);
  }

  intentosEnZona = 0;

  int nuevoFrente = medirMediana3(true);
  Serial.print("Post-180° frente="); Serial.println(nuevoFrente);
}

// ============ ANÁLISIS Y ELECCIÓN DE RUTA ============
void analizarYDecidir(int dFrente) {
  int dIzq90, dIzq45, dDer45, dDer90;
  escanear180(dIzq90, dIzq45, dDer45, dDer90);

  Serial.print("MAPA 180° | I90:"); Serial.print(dIzq90);
  Serial.print(" I45:"); Serial.print(dIzq45);
  Serial.print(" F:");   Serial.print(dFrente);
  Serial.print(" D45:"); Serial.print(dDer45);
  Serial.print(" D90:"); Serial.println(dDer90);

  int sumaDer = dDer45 + dDer90;
  int sumaIzq = dIzq45 + dIzq90;

  bool sinSalida = (dIzq90 <= DIST_OBSTACULO && dIzq45 <= DIST_OBSTACULO &&
                    dDer45 <= DIST_OBSTACULO && dDer90 <= DIST_OBSTACULO);

  if (sinSalida || intentosEnZona >= MAX_INTENTOS_ZONA) {
    escaparSinSalida(sumaDer, sumaIzq);
    return;
  }

  int mejorScore = -1000;
  int elegido = 0; // 1=D45, 2=D90, -1=I45, -2=I90

  if (dDer45 > DIST_OBSTACULO) {
    int s = dDer45 + 15;
    if (dDer45 >= DIST_CAMINO_OK) s += 15;
    if (dDer90 < DIST_CRITICA)    s -= 45;
    if (ultimaDecision == -1 && intentosEnZona > 1) s -= 50;
    if (s > mejorScore) { mejorScore = s; elegido = 1; }
  }

  if (dDer90 > DIST_OBSTACULO) {
    int s = dDer90;
    if (dDer90 >= DIST_CAMINO_OK) s += 15;
    if (dDer45 < DIST_CRITICA)    s -= 25;
    if (ultimaDecision == -1 && intentosEnZona > 1) s -= 50;
    if (s > mejorScore) { mejorScore = s; elegido = 2; }
  }

  if (dIzq45 > DIST_OBSTACULO) {
    int s = dIzq45 + 15;
    if (dIzq45 >= DIST_CAMINO_OK) s += 15;
    if (dIzq90 < DIST_CRITICA)    s -= 45;
    if (ultimaDecision == 1 && intentosEnZona > 1) s -= 50;
    if (s > mejorScore) { mejorScore = s; elegido = -1; }
  }

  if (dIzq90 > DIST_OBSTACULO) {
    int s = dIzq90;
    if (dIzq90 >= DIST_CAMINO_OK) s += 15;
    if (dIzq45 < DIST_CRITICA)    s -= 25;
    if (ultimaDecision == 1 && intentosEnZona > 1) s -= 50;
    if (s > mejorScore) { mejorScore = s; elegido = -2; }
  }

  if ((elegido > 0 && dDer45 < 14) || (elegido < 0 && dIzq45 < 14)) {
    moveBackwardVel(VEL_RETROCESO, 140);
  }

  if (elegido == 1) {
    Serial.println("Decision -> Diagonal DERECHA (~50°)");
    turnRightCar(TIEMPO_GIRO_45);
  } else if (elegido == 2) {
    Serial.println("Decision -> DERECHA (~95°)");
    turnRightCar(TIEMPO_GIRO_90);
  } else if (elegido == -1) {
    Serial.println("Decision -> Diagonal IZQUIERDA (~50°)");
    turnLeftCar(TIEMPO_GIRO_45);
  } else if (elegido == -2) {
    Serial.println("Decision -> IZQUIERDA (~95°)");
    turnLeftCar(TIEMPO_GIRO_90);
  }

  // Exige > 33 cm libres enfrente antes de volver a avanzar
  for (int k = 0; k < 2; k++) {
    int checkFrente = medirMediana3(true);
    if (checkFrente > DIST_OBSTACULO + 5) break;
    Serial.println("Completando giro lateral para no chocar...");
    if (elegido > 0) turnRightCar(170);
    else             turnLeftCar(170);
  }
}

// ============ RESCATE SI LAS LLANTAS SE ATORARON ============
void rescateAtasco() {
  stopCar();
  Serial.println("ATASCO DETECTADO -> Retroceso fuerte y re-analisis!");
  moveBackwardVel(VEL_RESCATE, 320);
  intentosEnZona++;
  int dFrente = medirMediana3(true);
  analizarYDecidir(dFrente);
}

// ============ SETUP ============
void setup() {
  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);

  motorIzq(0);
  motorDer(0);
  Serial.begin(9600);
  Serial.println("Iniciando robot...");

  anguloServo = 0;
  ultimaDistFrente = DIST_MAX_VISION;
  delay(800);

  // Prueba visual de los 180° al encender (+45, +90, 0, -45, -90, 0)
  servoIrA(45);  delay(200);
  servoIrA(90);  delay(350);
  servoIrA(0);   delay(200);
  servoIrA(-45); delay(200);
  servoIrA(-90); delay(350);
  servoACentro();

  delay(1000);
  Serial.println("Listo.");
}

// ============ LOOP PRINCIPAL ============
void loop() {
  delay(40);

  int d = avanzando ? medirUnaVez(true) : medirMediana3(true);

  if (d > DIST_OBSTACULO) {
    ultimaDistFrente = d;

    if (!avanzando) {
      moveForwardCar((d <= DIST_PRECAUCION) ? VEL_LENTA : VEL_IZQ,
                     (d <= DIST_PRECAUCION) ? VEL_LENTA : VEL_DER);
      distRefAtasco = d;
      tiempoRefAtasco = millis();
      return;
    }

    if (millis() - inicioAvanceMs >= TIEMPO_AVANCE_REAL) {
      intentosEnZona = 0;
    }

    // Vigilante anti-atasco dentro de los 90 cm
    if (d >= 90) {
      distRefAtasco = d;
      tiempoRefAtasco = millis();
    } else if (abs(d - distRefAtasco) > TOLERANCIA_PROGRESO) {
      distRefAtasco = d;
      tiempoRefAtasco = millis();
    } else if (millis() - tiempoRefAtasco >= TIEMPO_MAX_SIN_PROGRESO) {
      rescateAtasco();
      return;
    }

    if (d <= DIST_PRECAUCION) {
      moveForwardCar(VEL_LENTA, VEL_LENTA);
    } else {
      moveForwardCar(VEL_IZQ, VEL_DER);
    }
    return;
  }

  // OBSTÁCULO DETECTADO (<= 28 cm) -> FRENAR AL INSTANTE Y CONFIRMAR
  stopCar();
  delay(35);

  int distFrente = medirMediana3(true);
  ultimaDistFrente = distFrente;

  if (distFrente > DIST_OBSTACULO) {
    return;
  }

  intentosEnZona++;
  Serial.print("Obstaculo a "); Serial.print(distFrente);
  Serial.println(" cm -> Retrocediendo un poco para analizar...");

  // Siempre retrocede un poco antes de analizar
  if (distFrente < DIST_CRITICA) {
    moveBackwardVel(VEL_RETROCESO, 240);
  } else {
    moveBackwardVel(VEL_RETROCESO, 150);
  }

  distFrente = medirMediana3(true);
  analizarYDecidir(distFrente);
}
