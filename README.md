# monco-fx

Modelos de pedais e outro hardware de áudio em plugin (VST3 / CLAP / VST2), feitos com [DPF](https://github.com/DISTRHO/DPF).
Todos os pedais juntam-se no plugin **Pedalboard**, a mesma cadeia do rack do [Kerf](https://kerf.monco.io).

Página do produto: `index.html` na raiz (GitHub Pages). O catálogo de plugins e o roadmap estão em duas listas no topo do script (`PLUGINS` e `NEXT`); as imagens vivem em `docs/img/`.

## Pedais

| Pedal | Estado | Notas |
|---|---|---|
| Pedalboard | v0.1 | todos os pedais do motor numa pedalboard, como no Kerf: Kerf Comp, Drive, Bits e Reverb, Green Ringer, Valve Channel e Kappa Hybrid 60. Arrastar um pedal pelo nome muda a ordem, × tira-o da pedalboard (fica com os valores), o quadro + depois do último pedal (sempre visível) abre a lista dos que estão fora e volta a pô-los no fim; quando estão todos na pedalboard fica esbatido; footswitch por pedal e Bypass geral. A ordem é o estado `chain` (ids separados por vírgulas, como nos projetos do Kerf); os parâmetros têm índices fixos (16 por pedal), por isso a automação não se perde quando o motor ganha pedais ou parâmetros. UI NanoVG |
| Kerf Comp, Drive, Bits, Reverb | v0.1 | os quatro pedais do Kerf, cada um como plugin (`plugins/Kerf*`): o mesmo DSP do motor em modo streaming, todos os controlos no pedal e o footswitch como Bypass. Começam com o Mix ligado (no motor e na Pedalboard começam a 0, sem efeito). O código comum está em `plugins/common/` (`SinglePedalPlugin.hpp`, `SinglePedalUI.hpp` e `PedalLook.hpp`, o desenho que a Pedalboard também usa) |
| Green Ringer (Dan Armstrong) | v0.2 | octave-up, modelo de circuito; parâmetros Drive, Level, Mix, Balance, Diode (Si/Ge), Wear; sem UI própria (usa os controlos do DAW); na Pedalboard é o pedal verde Ringer, a imagem na página do produto (`docs/img/green-ringer.png`, recortada de `pedalboard.png`) |
| Kappa Hybrid 60 | v0.1 | pré de guitarra do Vexel Kappa Hybrid 60 (tese de mestrado de David Ferreira Marques): entrada Hi-Z/linha, 2x 12AU7, overdrive 12AX7, EQ ativa 4 bandas, filtro high/low cut, compressão natural das válvulas (deriva do cátodo + bloqueio de grelha), simulação Fane Medusa 100 em caixa fechada com SM57 (FIR a partir do datasheet), olho mágico como VU; UI NanoVG |
| Valve Channel | v0.1 | pré de válvulas (esquema DMP-1g: EF86 → 13D9 → 5814A) + EQ de consola; Gain Mic/Line, Mic Z, Pad, High/Mid/Low/HPF, EQ, Phase, fader, Output, Power; UI NanoVG |

## Motor (engine)

`engine/` junta todos os pedais numa biblioteca com uma API em C (`engine/monco_fx.h`): catálogo em JSON,
criar um pedal pelo id, mudar parâmetros e processar um buffer mono. A cadeia (ordem, ligar/desligar) fica
do lado de quem usa o motor. É assim que o [Kerf](https://kerf.monco.io) usa os pedais, compilado para
WebAssembly.

| Id | Pedal | Notas |
|---|---|---|
| `kerf.comp` | Kerf Comp | aproxima o RMS da slice de um nível alvo; *offline* (precisa da slice inteira) |
| `kerf.bits` | Kerf Bits | redução de bits |
| `kerf.drive` | Kerf Drive | overdrive tanh |
| `kerf.reverb` | Kerf Reverb | ecos curtos/longos normalizados ao pico; *offline* |
| `monco.greenringer` | Green Ringer | o DSP do plugin |
| `monco.valvechannel` | Valve Channel | o DSP do plugin (o Power fica escondido: o rack liga e desliga) |
| `monco.kappa60` | Kappa Hybrid 60 | o DSP do plugin (Power e medidor escondidos) |

Num plugin, o motor corre em modo *streaming* (`mfx_set_streaming`, API 3): os pedais *offline* passam a
aceitar blocos de qualquer tamanho. O Comp segue um RMS corrido (300 ms, ganho até +18 dB) em vez do RMS
da slice; o Reverb faz os ecos com linhas de atraso e a cauda difusa por convolução particionada (blocos
de 256, por isso a cauda chega 256 amostras depois) e não normaliza ao pico. O teste compara o Reverb em
streaming com a convolução direta e confirma que o tamanho dos blocos não muda o resultado.

Os quatro pedais `kerf.*` são o porte exato dos efeitos que o Kerf tinha em JavaScript (o teste compara-os
amostra a amostra com o código original).

```sh
source ../emsdk/emsdk_env.sh   # Emscripten
make wasm                       # bin/wasm/monco-fx.js (wasm embutido) + testes
```

Para atualizar o Kerf, copia `bin/wasm/monco-fx.js` para `kerf/vendor/monco-fx.js`.
Para juntar um pedal novo: descreve os parâmetros (`ParamInfo`), implementa `mfx::Pedal` e acrescenta-o a
`kRegistry` em `engine/monco_fx.cpp`.

## Controlador de pé (ESP32-C3 / S3)

`firmware/monco-ctl/` é o firmware de um controlador para a Pedalboard: um ESP32-C3 ou S3 (qualquer ESP32 com USB nativo e Bluetooth LE) com dois
footswitches, e `ctl/` é a app do telemóvel que fala com ele por Bluetooth.

- **NAV** (GPIO 4 → GND): carregar = pedal seguinte (para a direita), segurar 0,6 s = pedal anterior
- **ON** (GPIO 5 → GND): liga e desliga o pedal selecionado
- **Telemóvel** (Chrome para Android): abre <https://fx.monco.io/ctl/>, toca em
  *Ligar por Bluetooth* e escolhe `monco-ctl`; o menu do Chrome instala-a no ecrã inicial como app, e
  depois funciona sem internet. Mostra o pedal selecionado aberto com todos os controlos, com o aspeto da
  Pedalboard, e uma tira dos pedais à esquerda e à direita: desliza ou toca na tira para mudar de pedal,
  arrasta um knob para cima ou para baixo (dois toques voltam ao valor de origem), o footswitch liga e
  desliga, e o Bypass é o da pedalboard toda. O Wi-Fi do telemóvel fica livre. O Safari não tem Web
  Bluetooth, por isso no iPhone não funciona.
- **LED** (GPIO 6 → resistência de 220–330 Ω → LED → GND): aceso = pedal selecionado ligado, apagado =
  desligado, a piscar devagar = sem plugin. Se a placa tiver LED RGB, esse também mostra: verde = ligado,
  vermelho = desligado, azul a piscar = sem plugin
- **Interruptor fixo**: com `ON_LATCHING 1` em `config.h`, cada mudança do interruptor do GPIO 5 (fechar ou
  abrir) liga ou desliga o pedal; por omissão é um botão de pressão
- **RESONA**: o mesmo controlador faz a pergunta e resposta do [RESONA](https://resona.monco.io/): o
  pedal do GPIO 4 é o AltGr (ouvir e responder), o do GPIO 5 é o Ctrl (segurar para gravar uma amostra) e o
  LED acende enquanto o RESONA ouve. O ESP manda as linhas `sw nav|on 1|0` a cada toque e largar; o plugin
  ignora-as
- **Testar os pinos**: <https://fx.monco.io/ctl/test.html> (Chrome ou Edge no PC, com o DAW fechado) mostra
  cada toque e liga e desliga o LED
- **Caixa**: os ficheiros 3D da caixa e dos botões ficam em `firmware/monco-ctl/`, ao lado do firmware

O plugin encontra o controlador sozinho pela porta USB nativa do ESP32 (num S3 com duas portas, a marcada **USB**, não a UART): uma
thread procura portas USB CDC, diz `hello` e espera `monco-ctl 1`. Funciona em qualquer DAW, sem MIDI, e
o controlador sabe sempre a ordem da pedalboard e os valores. As mudanças vindas do controlador entram no
`run()` e o plugin pede ao host para as registar (`requestParameterValueChange`); em VST3 o DAW e a UI
acompanham-nas, em CLAP o som muda mas o host pode não mostrar o valor novo. Só uma instância da
Pedalboard usa o controlador de cada vez.

Entre o controlador e o telemóvel vai o Nordic UART Service (BLE), com as mesmas linhas: a app diz `sync`
e recebe a pedalboard inteira (catálogo, cadeia, seleção, on/off e valores), depois cada mudança; o que
ela pede (`next`, `prev`, `sel`, `on`, `set`, `bypass`) segue para o plugin. O ESP manda as notificações
aos poucos (`BLE_CHUNK` e `BLE_PACE_MS` em `config.h`), porque o stack BLE perde as que não cabem. O plugin abre a porta com DTR e RTS em baixo: no USB do
ESP32 são as linhas de boot e reset, e DTR em cima num reset arranca o chip em modo de gravação. O protocolo (linhas de texto) está em
`plugins/Pedalboard/Controller.hpp`.

```sh
arduino-cli core install esp32:esp32
arduino-cli compile -b esp32:esp32:esp32c3:CDCOnBoot=cdc firmware/monco-ctl   # esp32s3 para um S3
arduino-cli upload  -b esp32:esp32:esp32c3:CDCOnBoot=cdc -p COM5 firmware/monco-ctl
```

Se depois de gravar ficar calado, ainda está no bootloader: carrega em RST. `tools/controller-test.cpp`
liga-se ao controlador com o código do plugin, sem DAW, e mostra o que os botões e o telemóvel pedem.
**App Android** (`android-app/`): a mesma app `ctl/` num APK (Capacitor), com Bluetooth nativo. O
WebView do Android não tem Web Bluetooth, por isso `src/native-ble.js` põe um `navigator.bluetooth` por
cima do plugin `@capacitor-community/bluetooth-le`, só com o que a página usa, e guarda o controlador:
a app liga-se sozinha ao abrir e mantém o ecrã ligado. Não precisa de HTTPS nem do Chrome.
O APK de debug mais recente está em `ctl/monco-ctl.apk`:
<https://github.com/dferreiramarques/monco-fx/raw/main/ctl/monco-ctl.apk>.

```sh
cd android-app
npm install
npm run apk        # android/app/build/outputs/apk/debug/app-debug.apk
```

Precisa de um JDK 21 (o do Android Studio: `JAVA_HOME` = `...\Android Studio\jbr`) e do Android SDK
(`ANDROID_HOME`), com `platforms;android-37` e `build-tools`.

Para mexer na app sem o controlador, sirva `ctl/` em `localhost` (o Web Bluetooth só funciona em HTTPS ou
`localhost`).


### Versões e atualizações

Cada peça diz a sua versão pela ligação que já existe: o plugin (`PB_VERSION_*` em
`plugins/Pedalboard/PedalboardShared.hpp`) manda `ver plugin x.y.z` ao ESP; o firmware (`FW_VERSION` em
`firmware/monco-ctl/config.h`) manda `ver fw x.y.z` ao plugin e ao telemóvel; a app tem `APP_VERSION` em
`ctl/index.html` (e `versionName` em `android-app/android/app/build.gradle`).

Só a app do telemóvel vai à internet: lê `https://fx.monco.io/versions.json` ao arrancar, mostra um aviso com
o link do que estiver desatualizado e manda `latest plugin x.y.z` / `latest fw x.y.z` ao ESP, que os passa ao
plugin; a Pedalboard mostra "Update available" no cabeçalho sem nunca se ligar à rede.

Ao publicar uma versão nova: subir o número no código e em `versions.json` (na raiz do site).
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

No Windows, sem WSL: com o mingw-w64 do [WinLibs](https://winlibs.com) (`winget install BrechtSanders.WinLibs.POSIX.UCRT`)
e o Git Bash, `tools/build-windows.sh Pedalboard` compila o VST3 e o CLAP para `bin-win/` (o `mingw32-make`
do Windows põe em minúsculas o nome do formato nas regras do DPF, por isso o script compila esses objetos à parte).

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
