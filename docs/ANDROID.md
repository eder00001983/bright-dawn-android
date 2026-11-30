# Bright Dawn no Android (experimental, sem teste)

Este port foi escrito lendo o código do pre.226 e **nunca foi compilado nem rodado**. Espere erros nas primeiras
compilações. O APK é feito pelo GitHub Actions (`.github/workflows/android.yml`); o jogo em si, não: a biblioteca
do jogo é feita no seu computador, a partir da sua ROM.

## 1. Fazer o APK (na nuvem, sem instalar nada)

1. Crie um repositório no GitHub com este código (ou um fork do BoneyKK/Bright-Dawn com estes arquivos por cima).
2. Em **Actions → Android → Run workflow**.
3. Quando terminar, baixe os artefatos do run:
   - `bright-dawn-apk`: o `.apk` (assinado com a chave de debug, para instalar no seu celular);
   - `bright-dawn-host-tools`: o programa para o computador e o builder (passo 2).
4. Se o run falhar, baixe `android-native-build-logs` (se existir) e abra o log do passo que falhou: o erro do
   compilador está lá.

O APK sozinho abre o launcher e joga **interpretado** (lento). Para jogar bem, faça o passo 2.

## 2. A biblioteca do jogo (no seu computador Linux ou WSL)

O app não compila nada no celular. O jogo traduzido (`bright-dawn-game.so`) precisa ser feito antes:

```
tar xzf bright-dawn-host-linux-x86_64.tar.gz
cd bright-dawn
./make-game-library.sh /caminho/para/sua-rom.nds
```

O script baixa o NDK (cerca de 600 MB, se `ANDROID_NDK_HOME` não estiver definido), traduz o código da ROM e
compila para arm64. Leva um bom tempo e usa vários GB de disco temporário.

**O pacote do computador e o APK têm de ser do mesmo run do workflow**: o app só carrega uma biblioteca feita para a
mesma versão (`0.1.0-android.N`).

## 3. Colocar tudo no celular

Instale o APK (permita instalar de fontes desconhecidas), abra o app uma vez e feche. Depois, com `adb`:

```
adb shell mkdir -p /sdcard/Android/data/org.brightdawn.android/files/game
adb push bright-dawn-game.so /sdcard/Android/data/org.brightdawn.android/files/game/bright-dawn-game.so
adb push sua-rom.nds /sdcard/Android/data/org.brightdawn.android/files/
```

Ao abrir o app, o launcher usa o primeiro `.nds` dessa pasta. Os saves, as configurações e os logs
(`logs/bright-dawn-*.log`) ficam na mesma pasta: **se algo der errado, o log de lá é o que eu preciso ver.**

## O que é diferente no Android

- Renderer padrão: o do sistema; 3D: pelo processador (o caminho que exige menos do driver). Vulkan e 3D por GPU
  podem ser ligados em Settings.
- Um dedo na tela age como o stylus (o SDL transforma toque em mouse). Não há controles virtuais: use um
  controle Bluetooth/USB.
- O programa roda numa thread com 16 MB de pilha (`src/app/main.cpp`).
- A biblioteca é copiada para a pasta privada do app antes de ser carregada (`src/runtime/game_library_host.cpp`);
  o app usa `targetSdk 28` para o sistema permitir isso.

## Pendente

Controles na tela, escala do launcher para toque, seletor de ROM do sistema, teste do 3D por GPU (Vulkan) e
medição de desempenho.
