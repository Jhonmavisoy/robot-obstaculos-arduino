# Robot de obstáculos con Arduino 🤖

Robot que avanza, mide distancias con un sensor ultrasónico y esquiva obstáculos girando un servo para buscar el camino libre.

## Hardware

| Componente | Pines |
| --- | --- |
| Puente H — motor izquierdo | ENA 6, IN1 8, IN2 10 |
| Puente H — motor derecho | ENB 5, IN3 13, IN4 12 |
| Sensor ultrasónico HC-SR04 | TRIG 2, ECHO 3 |
| Servo 360° | 7 |

## Cómo se comporta

- Avanza a velocidad de crucero mientras no haya nada delante.
- Baja la velocidad entre 40 y 28 cm.
- A 28 cm frena, retrocede y mueve el servo para escanear a los lados.
- Si la ruta está despejada (más de 34 cm), gira hacia ese lado y sigue.
- A menos de 15 cm retrocede un poco más antes de escanear.

Las constantes `DIST_*` y `VEL_*` al inicio del archivo ajustan todo el comportamiento.

## Inversión de motores

Si un motor gira al revés, cambia `INVERTIR_IZQ` o `INVERTIR_DER`.

## Uso

1. Abre `Robot_Obstaculos.ino` en el IDE de Arduino.
2. Selecciona la placa Arduino UNO y el puerto.
3. Carga el sketch.
4. Alimenta los motores con una fuente aparte y conecta las tierras en común.
