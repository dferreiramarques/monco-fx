# pedalboard-vst

Modelos de pedais de efeito em plugin (VST3 / CLAP / VST2), feitos com [DPF](https://github.com/DISTRHO/DPF).
Objetivo: juntar os pedais numa pedalboard VST.

## Pedais

| Pedal | Estado | Notas |
|---|---|---|
| Green Ringer (Dan Armstrong) | v0.2 | octave-up, modelo de circuito; parâmetros Drive, Level, Mix, Balance, Diode (Si/Ge), Wear |

## Compilar

```sh
git clone --recursive <este repo>
make            # nativo (Linux)
make windows    # cross-compile Windows 64-bit (precisa de mingw-w64)
```

Os binários ficam em `bin/`. No Windows, a pasta `GreenRinger.vst3` vai para
`C:\Program Files\Common Files\VST3\`.

## Ferramentas de teste

`tools/green-ringer/` tem renders offline do DSP (sinusoide, solo de guitarra sintetizado, comparação do Wear):

```sh
g++ -O2 -o sine tools/green-ringer/sine.cpp && ./sine
```

## Modelo do Green Ringer

C1 HPF → Q1 inversor (ganho R4/R5 ≈ 2,9) → Q2 PNP divisor de fase com saturação assimétrica →
C2/C3 + D1/D2 ∥ R8/R9 retificação de onda completa no nó R10∥R11 (Newton por amostra) →
Q3 seguidor → C4 HPF. Oversampling 4x.

**Wear** simula perda eletrónica: tolerâncias fixas de componentes, quebra de tensão da bateria,
deriva lenta de polarização, ripple a 50 Hz e ruído de fundo. 0 % = circuito ideal.
