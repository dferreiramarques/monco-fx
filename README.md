# monco-fx

Modelos de pedais e outro hardware de áudio em plugin (VST3 / CLAP / VST2), feitos com [DPF](https://github.com/DISTRHO/DPF).
Objetivo: juntar os pedais numa pedalboard VST.

Página do produto: `index.html` na raiz (GitHub Pages). O catálogo de plugins e o roadmap estão em duas listas no topo do script (`PLUGINS` e `NEXT`); as imagens vivem em `docs/img/`.

## Pedais

| Pedal | Estado | Notas |
|---|---|---|
| Green Ringer (Dan Armstrong) | v0.2 | octave-up, modelo de circuito; parâmetros Drive, Level, Mix, Balance, Diode (Si/Ge), Wear; sem UI |
| Kappa Hybrid 60 | v0.1 | pré de guitarra do Vexel Kappa Hybrid 60 (tese de mestrado de David Ferreira Marques): entrada Hi-Z/linha, 2x 12AU7, overdrive 12AX7, EQ ativa 4 bandas, filtro high/low cut, compressão natural das válvulas (deriva do cátodo + bloqueio de grelha), simulação Fane Medusa 100 em caixa fechada com SM57 (FIR a partir do datasheet), olho mágico como VU; UI NanoVG |
| Valve Channel | v0.1 | pré de válvulas (esquema DMP-1g: EF86 → 13D9 → 5814A) + EQ de consola; Gain Mic/Line, Mic Z, Pad, High/Mid/Low/HPF, EQ, Phase, fader, Output, Power; UI NanoVG |

## Motor (engine)

`engine/` junta todos os pedais numa biblioteca com uma API em C (`engine/monco_fx.h`): cat�logo em JSON,
criar um pedal pelo id, mudar par�metros e processar um buffer mono. A cadeia (ordem, ligar/desligar) fica
do lado de quem usa o motor. � assim que o [Kerf](https://kerf.monco.io) usa os pedais, compilado para
WebAssembly.

| Id | Pedal | Notas |
|---|---|---|
| `kerf.comp` | Kerf Comp | aproxima o RMS da slice de um n�vel alvo; *offline* (precisa da slice inteira) |
| `kerf.bits` | Kerf Bits | redu��o de bits |
| `kerf.drive` | Kerf Drive | overdrive tanh |
| `kerf.reverb` | Kerf Reverb | ecos curtos/longos normalizados ao pico; *offline* |
| `monco.greenringer` | Green Ringer | o DSP do plugin |
| `monco.valvechannel` | Valve Channel | o DSP do plugin (o Power fica escondido: o rack liga e desliga) |
| `monco.kappa60` | Kappa Hybrid 60 | o DSP do plugin (Power e medidor escondidos) |

Os quatro pedais `kerf.*` s�o o porte exato dos efeitos que o Kerf tinha em JavaScript (o teste compara-os
amostra a amostra com o c�digo original).

```sh
source ../emsdk/emsdk_env.sh   # Emscripten
make wasm                       # bin/wasm/monco-fx.js (wasm embutido) + testes
```

Para atualizar o Kerf, copia `bin/wasm/monco-fx.js` para `kerf/vendor/monco-fx.js`.
Para juntar um pedal novo: descreve os par�metros (`ParamInfo`), implementa `mfx::Pedal` e acrescenta-o a
`kRegistry` em `engine/monco_fx.cpp`.

## Instalar (Windows)

Na [última release](https://github.com/dferreiramarques/monco-fx/releases/latest):

- **Instalador**: `monco-fx-setup-windows-x64.exe` (escolhe plugins e formatos; desinstala-se pelas aplicações do Windows)
- **Ficheiro direto**: `<Plugin>.vst3` para arrastar para `C:\Program Files\Common Files\VST3\` (e `<Plugin>.clap` para a pasta CLAP)
- **Zips**: todos os plugins ou um por plugin

Instalação manual a partir dos zips:

- **VST3**: copia a pasta `<Plugin>.vst3` para `C:\Program Files\Common Files\VST3\`
- **CLAP**: copia `<Plugin>.clap` para `C:\Program Files\Common Files\CLAP\`
- **VST2**: copia `<Plugin>-vst.dll` para a pasta VST2 do teu DAW (só se precisares)

Depois volta a procurar plugins no DAW (aparecem com o fabricante **monco**). Os binários não estão
assinados, por isso o Windows pode avisar ao descompactar.

## Compilar

```sh
git clone --recursive https://github.com/dferreiramarques/monco-fx
make            # nativo (Linux)
make windows    # cross-compile Windows 64-bit (precisa de mingw-w64)
make -C plugins/ValveChannel jack   # standalone JACK (Linux) para testar a UI
```

Os binários ficam em `bin/`. No Windows, a pasta `GreenRinger.vst3` vai para
`C:\Program Files\Common Files\VST3\`.

Para gerar uma release localmente: `tools/make-release.sh <versão>` (instalador NSIS, ficheiros diretos, zips e checksums em `release/<versão>/`).
Para publicar: *Actions → Release → Run workflow* com a versão; o workflow compila tudo e cria a release com as notas de `packaging/release-notes.md`.

## Ferramentas de teste

`tools/green-ringer/` tem renders offline do DSP (sinusoide, solo de guitarra sintetizado, comparação do Wear):

```sh
g++ -O2 -o sine tools/green-ringer/sine.cpp && ./sine
g++ -O2 -o vct tools/valve-channel-test.cpp && ./vct      # THD por posição de ganho + resposta do EQ
g++ -O2 -o kt tools/kappa-test.cpp && ./kt                # Kappa: nível e THD por ganho/OD
```

## Modelo do Green Ringer

C1 HPF → Q1 inversor (ganho R4/R5 ≈ 2,9) → Q2 PNP divisor de fase com saturação assimétrica →
C2/C3 + D1/D2 ∥ R8/R9 retificação de onda completa no nó R10∥R11 (Newton por amostra) →
Q3 seguidor → C4 HPF. Oversampling 4x.

**Wear** simula perda eletrónica: tolerâncias fixas de componentes, quebra de tensão da bateria,
deriva lenta de polarização, ripple a 50 Hz e ruído de fundo. 0 % = circuito ideal.

## Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org).

- Committers and reviewers: [David Ferreira Marques](https://github.com/dferreiramarques)
- Approvers: [David Ferreira Marques](https://github.com/dferreiramarques)
- Only the binaries built by the `Release` workflow from this repository are signed.

Privacy policy: this program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it. Full policy: https://dferreiramarques.github.io/monco-fx/privacy.html

Configuração da assinatura: [packaging/signpath/README.md](packaging/signpath/README.md).

## Licença

[MIT](LICENSE) © 2026 David Ferreira Marques. Os binários incluem código de terceiros com licenças
permissivas (DPF, pugl, NanoVG, cabeçalhos VST2/CLAP, fontes DejaVu, Lobster e Fira Sans): ver
[packaging/THIRD_PARTY_NOTICES.txt](packaging/THIRD_PARTY_NOTICES.txt).
