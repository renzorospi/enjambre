<p align="center">
  <img src="fotos/IMG_0113.jpeg" alt="ENJAMBRE — boot screen" width="24%">
  <img src="fotos/IMG_0130.jpeg" alt="ENJAMBRE — gameplay" width="24%">
  <img src="fotos/IMG_0131.jpeg" alt="ENJAMBRE — GB + GBC link sync" width="24%">
  <img src="fotos/WhatsApp%20Image%202026-04-15%20at%2005.46.49.jpeg" alt="ENJAMBRE — emulador" width="24%">
</p>

# ENJAMBRE

*[Leer en inglés / Read in English →](README.en.md)*

Un arpegiador orgánico para Game Boy con sync por cable link.

Criaturas vivas flotan dentro de una membrana. Un playhead invisible las
recorre **columna por columna** de izquierda a derecha, y cuando pasa
por una columna con boids vivos, cada uno dispara una nota según su
altura en pantalla y la escala armónica activa. La **distancia
horizontal** entre boids define el ritmo: dos boids lejanos dejan más
silencio entre notas; dos juntos se tocan casi al unísono.

Conecta un Arduinoboy en modo **mGB** y el arpegiador se engancha al
clock MIDI de tu DAW, mostrando en pantalla el BPM medido y cualquier
nota que llegue. Conecta otro Game Boy con ENJAMBRE y se sincronizan
solos, incluso desconectando y volviendo a conectar el cable.

**por Renzo Rospigliosi — [@renzorospi](https://instagram.com/renzorospi)**

---

## 🎮 Probar online

No necesitas consola: puedes probar ENJAMBRE directamente en el navegador en:

**[enjambre.lirioblancolab.com](https://enjambre.lirioblancolab.com)**

Funciona con teclado, gamepad y controles táctiles en móvil.

---

## Controles

| Botón | Acción |
|-------|--------|
| **D-pad** | Mover cursor |
| **A** | Colocar boid (máx. 16) |
| **B** | Eliminar el boid más cercano |
| **START** | Cambiar BPM (8 presets: 30–225) |
| **SELECT hold** | Panel armónico (ver abajo) |

### Panel Armónico (SELECT sostenido)

Mientras mantienes **SELECT**, la fila inferior muestra raíz, escala,
canal de noise y subdivisión: `C3 PENTA M  N+ 1/8`.

| Combo | Acción |
|-------|--------|
| **SELECT + ↑/↓** | Raíz ±1 semitono |
| **SELECT + ←/→** | Cambiar escala |
| **SELECT + A** | Activar / desactivar canal de noise |
| **SELECT + B** | Ciclar subdivisión (1/2 → 1/4 → 1/8 → 1/6 → 1/16) |
| **SELECT + START** | Forzar re-detección del cable link |

Al soltar SELECT los cambios se guardan en SRAM.

### Escalas

| Nombre | Patrón |
|--------|--------|
| PENTA M | Pentatónica Mayor (C D E G A) |
| PENTA m | Pentatónica Menor (C Eb F G Bb) |
| MINOR H | Menor Armónica (C D Eb F G Ab B) |
| DORICA | Dórica (C D Eb F G A Bb) |
| WHOLE T | Tonos Enteros (C D E F# G# A#) |
| CROMAT | Cromática |
| MAJOR | Mayor / Jónica (C D E F G A B) |

### Subdivisiones

| Valor | Ticks MIDI/columna | Descripción |
|-------|--------------------|-------------|
| 1/2   | 48 | Mitades — pulso lento |
| 1/4   | 24 | Negras — 1 columna = 1 tiempo |
| 1/8   | 12 | Corcheas (default) |
| 1/6   | 8  | Tresillos de corchea |
| 1/16  | 6  | Semicorcheas |

---

## Header / Testigo de Sync

Fila superior (20 caracteres):

```
MST 120 1/8  N+ LNK
│   │   │    │  └── estado del link (LNK / CLK / nota MIDI)
│   │   │    └───── canal noise (N+ / N-)
│   │   └────────── subdivisión
│   └────────────── BPM (preset si MST, medido si SLV)
└────────────────── modo:  DET = detectando (2s al boot)
                           MST = master (emite clock)
                           SLV = slave  (recibe clock)
```

Indicadores de actividad:

| Texto | Significado |
|-------|-------------|
| **LNK** | SLV enganchado, recibiendo clock |
| **CLK** | Flash por cada tick MIDI (0xF8) recibido |
| **C3, F#4, …** | Última nota MIDI recibida (mGB / otro GB) |

---

## Link Cable Sync

ENJAMBRE soporta sincronización automática por cable link, compatible
con **Arduinoboy** en modo **mGB** y **Game Boy a Game Boy**.

### Cómo funciona

1. Al arrancar, ENJAMBRE escucha por el puerto serial durante ~2 seg. → **DET**
2. Si detecta MIDI clock (0xF8) o notas → se engancha como esclavo → **SLV**
3. Si no detecta nada → arranca como maestro → **MST**

Una vez en **MST**, cada ~3 segundos (con jitter aleatorio) abre una
breve ventana de escucha para permitir *hot-reconnect*: si otro
dispositivo empieza a enviar clock, ENJAMBRE se convierte en SLV sin
necesidad de reiniciar. También puedes forzar re-detección con
**SELECT + START**.

### Arduinoboy

Usa Arduinoboy en **modo 5 (mGB)**: forwardeo raw de bytes MIDI por
el cable link. ENJAMBRE lee el stream como MIDI estándar (24 PPQN) y
muestra cualquier nota que llegue en el indicador de actividad.

```
[DAW] → MIDI → [Arduinoboy modo mGB] → Link Cable → [Game Boy: ENJAMBRE]
```

### Game Boy a Game Boy

Conecta dos Game Boys con cable link, ambos ejecutando ENJAMBRE:

1. Enciende el primero → no detecta clock → se vuelve **MST**
2. Enciende el segundo → detecta clock → **SLV**

El maestro envía 6 MIDI clocks por columna. El esclavo sigue el tempo
del maestro. Ambos arpegiadores avanzan al unísono pero cada uno toca
su propio patrón de boids con su propia escala y canal de noise.

Si desconectas y vuelves a conectar el cable, **se re-sincronizan
solos** gracias al listen-window aleatorio del master. Si no, fuerza
el redetect con **SELECT + START** en cualquiera de los dos.

```
[GB MST: ENJAMBRE] ← Link Cable → [GB SLV: ENJAMBRE]
```

### Protocolo

| Byte | Significado |
|------|-------------|
| 0xF8 | MIDI Timing Clock (24 PPQN) |
| 0xFA / 0xFB | MIDI Start / Continue |
| 0xFC | MIDI Stop |
| 0x90–0x9F | Note On (testigo visual) |
| 0x80–0x8F | Note Off |

La cantidad de ticks por columna depende de la subdivisión (ver tabla).

---

## Compilar

Requiere [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020).

```bash
make        # → enjambre.gb
make run    # abrir en SameBoy
make clean
```

## Specs

| | |
|-|-|
| ROM | 32 KB (1 banco) |
| Cartucho | MBC3 + RAM + BATTERY (0x13) |
| SRAM | 8 KB (estado + escala + raíz + subdiv + noise) |
| Tiles | 7 bio-tiles orgánicos (2bpp) |
| Audio | 4 canales (P1, P2, Wave, Noise) |
| Escalas | 7 LUTs × 16 grados |
| BPM | 30, 45, 60, 75, 90, 128, 180, 225 |
| Subdivisiones | 1/2, 1/4, 1/8, 1/6, 1/16 |
| Sync | MIDI raw 24 PPQN + running status via link cable |
| Boids | 16 máx. |

## Estructura

```
enjambre/
├── main.c        Boot + loop + sync
├── enjambre.c    Arpegiador + playhead columnar
├── sync.c/h      Link cable: ring buffer + MIDI parser + hot-reconnect
├── audio.c/h     Motor de audio (4 canales)
├── gfx.c/h       Tiles + flash + fade
├── scales.h      7 escalas (LUTs de semitonos)
├── assets.h      Bio-tiles (2bpp hex)
├── types.h       Estado persistente
├── data.c        Defaults + tablas (BPM, subdiv)
├── save.c/h      SRAM
└── Makefile
```

## Licencia

Creative Commons **CC BY-SA 4.0** — libre para usar, remixar y
redistribuir con atribución y la misma licencia.
