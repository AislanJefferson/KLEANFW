# Manual do Usuário — KLEANFW 0.5.4

Firmware customizado para **Quansheng UV-K1 / UV-K5 V3** (MCU PY32F071 + RF BK4829), baseado no **F4HWN 6.3.0**.
O KLEANFW é uma versão modificada do **GOGUFW 3.6.2** (Gogu-Qs), que por sua vez é baseado no F4HWN. É um projeto independente, sem afiliação ou endosso do Gogu-Qs, do F4HWN ou da Quansheng.
Este manual descreve o build **Fusion** (o preset oficial) do código atual, versão `v0.5.4`.

> [!CAUTION]
> Instale somente em rádios **UV-K1 / UV-K5 V3** (PY32F071 + BK4829). **Não** instale em UV-K5 V1/V2 ou em outros rádios com BK4819.
> Faça backup com o CHIRP antes de atualizar e mantenha uma imagem de recuperação DFU à mão.
> Leia os [avisos legais](#30-avisos-legais-e-licenças) antes de gravar o firmware ou transmitir: o scrambler e a criptografia são proibidos no radioamadorismo.

---

## Sumário

1. [Visão geral](#1-visão-geral)
2. [Instalação e atualização](#2-instalação-e-atualização)
3. [Conceitos básicos](#3-conceitos-básicos)
4. [Referência rápida de atalhos](#4-referência-rápida-de-atalhos)
5. [Tela principal (VFO / MR)](#5-tela-principal-vfo--mr)
6. [Menu](#6-menu)
7. [Ações das teclas laterais](#7-ações-das-teclas-laterais)
8. [Scan (varredura)](#8-scan-varredura)
9. [Messenger](#9-messenger)
10. [HEARD, Range Check e AUTO CHECK](#10-heard-range-check-e-auto-check)
11. [Criptografia: CryKey](#11-criptografia-crykey)
12. [Scrambler de voz (fixo e HOP)](#12-scrambler-de-voz-fixo-e-hop)
13. [Largura de banda: W, N e N+](#13-largura-de-banda-w-n-e-n)
14. [CALLTX (melodia de chamada)](#14-calltx-melodia-de-chamada)
15. [Rádio FM comercial](#15-rádio-fm-comercial)
16. [Search Frequency e Search Tone](#16-search-frequency-e-search-tone)
17. [Spectrum](#17-spectrum)
18. [Dual Watch e Full Watch](#18-dual-watch-e-full-watch)
19. [Apps overlay](#19-apps-overlay)
20. [Multiboot](#20-multiboot)
21. [F Lock e menu oculto (Service)](#21-f-lock-e-menu-oculto-service)
22. [Políticas por canal e ícones](#22-políticas-por-canal-e-ícones)
23. [Editor de texto](#23-editor-de-texto)
24. [Bloqueio de teclado e navegação UV-K1 × UV-K5](#24-bloqueio-de-teclado-e-navegação-uv-k1--uv-k5)
25. [CHIRP](#25-chirp)
26. [Dicas e melhores práticas](#26-dicas-e-melhores-práticas)
27. [Otimizações](#27-otimizações)
28. [Solução de problemas](#28-solução-de-problemas)
29. [Compilar a partir do código](#29-compilar-a-partir-do-código)
30. [Avisos legais e licenças](#30-avisos-legais-e-licenças)

---

## 1. Visão geral

O KLEANFW mantém o conjunto de recursos de rádio do F4HWN e do GOGUFW. Principais recursos (★ = adicionado pelo KLEANFW):

| Recurso | Resumo |
|---|---|
| **Messenger** | Mensagens de texto rádio-a-rádio por FSK, com ACK, retentativa e rascunhos |
| **HEARD / Range Check** | Lista das estações ouvidas e teste de alcance com várias estações (PING/PONG) |
| **AUTO CHECK** | Teste de alcance automático periódico em segundo plano |
| **Criptografia (CryKey)** ★ | Texto do Messenger cifrado (XTEA-CTR) com frase-senha compartilhada |
| **Scrambler HOP** ★ | Inversão de voz com portadora que salta a cada 500 ms |
| **CALLTX** | Melodia de chamada transmitida pelo rádio |
| **FM comercial** | 48 memórias nomeadas, 4 bandas e Live RSSI (via apps) |
| **Search** | Busca de frequência e de tom (CTCSS/DCS) com gravação em canal |
| **Spectrum** | Analisador de espectro em VFO ou em canais de memória |
| **Full Watch** | Escuta de até 4 canais (A, B e 2 prioritários) |
| **Apps overlay** | Até 96 aplicativos instaláveis (APRS, SSTV, jogos etc.), os do F4HWN v8 inclusive |
| **Multiboot** | Até 5 firmwares no rádio, com bancos de configuração separados |
| **F Lock STOCK** ★ | Na primeira instalação, TX restrito às faixas do UV-K5 original (144–148, 220–225 e 430–440 MHz) |

---

## 2. Instalação e atualização

### 2.1 Arquivos

| Arquivo | Uso |
|---|---|
| `KLEANFW-vX.Y.Z.bin` | Firmware normal |
| `KLEANFW-vX.Y.Z-multiboot.bin` | Firmware no formato multiboot do F4HWN (mesma imagem) |
| `KLEANFW_X.Y.Z_chirp_module.py` | Módulo CHIRP da mesma versão |
| `FM-Search-Apps.zip` | `FMVFO.app` + `FMMemory.app` (rádio FM, os **dois** são obrigatórios) e `Search.app` (necessário para F+4 e F+\*) |
| `SHA256SUMS.txt` | Somas de verificação dos arquivos |
| `Apps.zip` | Os apps do KLEANFW, o AirCopy, o APRS e o FlashMap adaptados (seção 19.5) e os oficiais Spectrum, Sonde e PMR446. Os jogos e as demonstrações ficam no catálogo do UV Studio |

### 2.2 Passo a passo

1. Faça backup do rádio com o CHIRP (o módulo antigo serve para o backup).
2. Grave o firmware pelo método de sua preferência (UV Studio, k5prog, DFU etc.).
3. Ligue o rádio normalmente e instale os `.app` pela página **Apps** do UV Studio (Armel). O AirCopy, o APRS e o FlashMap devem vir do `Apps.zip`, não do catálogo.
4. No CHIRP, carregue o **módulo da mesma versão** do firmware (seção 25).

> [!IMPORTANT]
> Apps feitos para a antiga API experimental GOGUFW 4–9 **não funcionam** e são rejeitados de propósito. Os apps oficiais do F4HWN v8 (API 5) e v7 (API 4) funcionam, com as exceções da seção 19.3. Os apps que usam a extensão do KLEANFW (FM VFO, FM Memory, Search, APRS RX/TX/Digi, ACARS RX, EPIRB 406 e Sonde MTS01) precisam de um build da versão 0.3.0 ou mais nova: os da 0.2.5 ou anterior abrem com `CHECK APP/FIRMWARE` e devem ser reinstalados. Sobre os apps que já estão no rádio, veja a seção 19.4.

### 2.3 Primeiro boot após instalar ou atualizar

- Na primeira vez, o multiboot cria um backup do firmware principal no slot 0 (`Init Main`). **Não desligue o rádio durante essa etapa.**
- **Quem já usava o KLEANFW mantém seus ajustes.** Quando a versão muda, o firmware só zera uma vez KEY_LOCK, MENU_LOCK, SET_KEY e SET_INV e corrige linhas do logo com caracteres inválidos e correções de dBm apagadas.
- **Na primeira instalação**, além disso, os ajustes da tabela abaixo passam para os valores do KLEANFW. Os canais, a calibração e as demais configurações ficam.
- **O `TXLock` é desligado em todos os canais e VFOs** na primeira instalação e ao vir do KLEANFW 0.4.0 ou anterior. Religue-o nos canais que só devem receber.
- Se você usava a CryKey pelo antigo `Crypto.app`, digite-a de novo em **MENU → Msg → CryKey** (seção 11).
- O rádio liga direto, sem tela de boas-vindas, bipes ou atraso (a opção `POnMsg` foi removida).

**Ajustes da primeira instalação:**

| Ajuste | Valor |
|---|---|
| `F1Shrt` / `F1Long` | MONITOR / SCRAMBLE |
| `F2Shrt` / `F2Long` | COMPAND RX / WIDE NARROW |
| `M Long` | MODE |
| `RxMode` | MAIN TX FULL RX |
| `Beep` | OFF |
| `SetRxA` | SOFT em AM e USB (em FM, não muda) |
| `SetRxG` | ON |
| `SetTmr` | OFF |
| `BLMin` / `BLMax` | 0 / 1 |
| `SetMet` / `SetGUI` | CLASSIC / TINY |
| `SetCtr` | 10 |
| `ScPri` / `PriCh1` | ON / canal 1024, criado com 146.520 MHz. Se o canal 1024 já estiver em uso, ele e o `PriCh1` não mudam |
| `F Lock` | STOCK |
| Rádio FM | Banda de 87,5–108 MHz. Se já houver um ajuste de FM gravado, ele não muda |

O rádio sabe que é a primeira instalação pela versão gravada na memória, que não existe ou é de outro firmware. Isso acontece:

- ao instalar o KLEANFW pela primeira vez, vindo do firmware original;
- ao vir de outro firmware, como o GOGUFW ou o F4HWN, mesmo que o rádio já tenha usado o KLEANFW antes dele;
- depois de um `Reset ALL`;
- num banco de configuração nunca usado (`SetCfg`, seção 20.1);
- depois de enviar pelo CHIRP uma imagem feita em outro firmware.

> [!TIP]
> `BLMax` = 1 é o nível de luz mais fraco. Se a tela ficar difícil de ler, aumente-o em **MENU → Display → BLMax**.

---

## 3. Conceitos básicos

### 3.1 Teclas

| Tecla | Nome neste manual |
|---|---|
| Teclado numérico | **0–9** |
| Asterisco | **\*** (STAR) |
| Função | **F** |
| Menu | **MENU** |
| Setas | **UP / DOWN** |
| Sair | **EXIT** |
| Botão lateral de cima | **SIDE1** (F1) |
| Botão lateral de baixo | **SIDE2** (F2) |
| Transmitir | **PTT** |

- **Curto** = apertar e soltar. **Segurar** = manter pressionado por mais de 400 ms.
- **F + tecla** = aperte F (aparece o ícone F), solte, e aperte a tecla. O modo F expira em 8 s.
- UP/DOWN repetem a cada 80 ms enquanto seguros.

### 3.2 Modos VFO e MR

- **VFO**: você digita/sintoniza qualquer frequência.
- **MR** (memória): você navega pelos 1024 canais gravados.
- **F+3** alterna entre VFO e MR, levando a frequência junto (veja 5.1). **F+2** alterna entre o VFO A e o B.

### 3.3 Barra de status (topo da tela)

| Indicador | Significado |
|---|---|
| **F** | Modo F armado |
| Cadeado | Teclado bloqueado |
| Envelope | Há mensagem não lida no Inbox |
| Elo de corrente | Resultado do AUTO CHECK (fixo = PONG recebido; piscando = sem resposta) |
| VOX | VOX ligado (tem prioridade sobre o ícone do AUTO CHECK) |
| `MO` | RxMode `MAIN ONLY` |
| `XB` | RxMode `CROSS BAND` |
| `DWR` / `DW` | Dual Watch alternando os VFOs: `DUAL RX RESPOND` / `MAIN TX DUAL RX` |
| `FWR` / `FW` | Full Watch alternando os canais: `FULL RX RESPOND` / `MAIN TX FULL RX` |
| `><` (HOLD) | Dual/Full Watch em pausa (durante e logo após uma recepção ou transmissão), ou o Messenger segurando o RX num canal (ACK/PONG em andamento) |
| `MENU` ou nome da categoria | Você está no menu |
| Lista de scan (`ALL`, nome, `+`) | Lista ativa durante a varredura (`+` = prioridade ligada) |
| Bateria | Nível, tensão ou porcentagem (conforme `BatTxt`) |

Com `SetTmr = ON`, o cronômetro de RX/TX ocupa o lugar de `MO`/`XB`/`DWR`/`FWR`/`><` enquanto o rádio recebe ou transmite; o indicador volta quando a recepção ou a transmissão termina (com Dual/Full Watch, primeiro como `><` durante a pausa).

---

## 4. Referência rápida de atalhos

### 4.1 Tela principal

| Atalho | Função |
|---|---|
| **F + MENU** | Abre o **Messenger** |
| **F + 0** | **Rádio FM** (precisa de `FMVFO.app` e `FMMemory.app`) |
| **F + 1** | VFO: próxima banda · MR: copia o canal para o VFO |
| **F + 2** | Alterna VFO A / B (com Full Watch: A → B → C → D) |
| **F + 3** | Alterna VFO / MR (MR→VFO: leva só a frequência · VFO→MR: canal com a mesma frequência) |
| **F + 4** | **Search Frequency** (precisa de `Search.app`) |
| **F + 5** | **Spectrum** |
| **F + 6** | Potência de TX (LOW1 → … → HIGH) |
| **F + 7** | **Lista de apps** |
| **F + 8** | Luz de fundo: sempre acesa → sempre apagada → configuração salva |
| **F + 9** | **CALLTX** (transmite a melodia de chamada) |
| **F + \*** | **Search Tone** (precisa de `Search.app`) |
| **F + UP/DOWN** | Squelch +1 / −1 (durante scan: troca a lista) |
| **F + SIDE1 / SIDE2** | Aumenta / diminui o passo de frequência |
| **Segurar F** | Bloqueia / desbloqueia o teclado |
| **Segurar 0–4, 6** | Mesmo efeito de F + tecla |
| **Segurar 5** | MR: muda a lista de scan do canal · VFO: liga/desliga a faixa de scan entre VFO A e B |
| **Segurar 7** | Liga / desliga o **VOX** (com o HOP ativo, não muda nada) |
| **Segurar 8** | **Reverse** (troca as frequências de RX e TX) |
| **Segurar 9** | Vai para o canal **1 Call** |
| **Segurar \*** | Inicia o **scan** |
| **\* curto** | Modo de digitação DTMF |
| **Segurar MENU** | Ação `M Long` (padrão: MODE; no scan: exclui o canal/frequência) |
| **Segurar EXIT** | Restaura o VFO, cancela F/DTMF/digitação e apaga a faixa de scan |

> [!NOTE]
> O HEARD **não tem atalho de teclado** no build atual: F+7 abre a lista de apps. Para abrir o HEARD, atribua a ação **HEARD** a uma tecla lateral ou ao `M Long` (seção 7).

### 4.2 Ao ligar o rádio

| Segurar ao ligar | Resultado |
|---|---|
| **MENU** | Seletor do Multiboot |
| **PTT + SIDE1** | Menu oculto (Service) liberado, abrindo em **F Lock** |

---

## 5. Tela principal (VFO / MR)

### 5.1 Digitando frequência ou canal

- **Em VFO**: digite 6 dígitos em MHz (7 dígitos acima de 1 GHz). Exemplo: `1 4 5 5 0 0` = 145,500 MHz. O formato vem da frequência de antes da digitação e não muda enquanto você digita. Acima de 1 GHz, o 1º dígito escolhe: `0` = abaixo de 1 GHz com 4 dígitos de MHz (`0 1 2 5 3 0 0` = 125,300 MHz), `1` = 1xxx MHz (`1 2 4 0 0 0 0` = 1240,000 MHz), `2` a `9` = 6 dígitos (`4 6 2 3 0 0` = 462,300 MHz, já que o máximo é 1300 MHz). Cada dígito já aplica o valor parcial; a frequência é ajustada à banda válida e ao passo.
- **Em MR**: digite até 4 dígitos do canal. Com 4 dígitos confirma na hora; senão confirma em cerca de 2 s (ou com **MENU**).
- **EXIT** apaga o último dígito; com todos apagados, restaura o VFO anterior.
- **Frequência digitada entra em simplex limpo**: ao digitar uma frequência no VFO, CTCSS/DCS (RX e TX), direção e valor do offset e Reverse voltam para OFF. Potência, largura de banda, passo, modulação e scrambler são mantidos. Para usar uma repetidora no VFO, configure `TxODir`, `TxOffs` e os tons **depois** de digitar a frequência, ou copie um canal gravado com **F+1**. Cancelar com EXIT restaura os valores anteriores.
- **F+3 de MR para VFO** leva ao VFO **só a frequência** do canal ativo, exata. CTCSS/DCS (RX e TX), direção e valor do offset, Reverse e scrambler (HOP incluído) ficam OFF. Modulação, largura de banda, potência, BusyCL, TX lock e PTT-ID vêm do VFO salvo daquela banda. O passo também, exceto quando a frequência não cai na grade dele: aí o VFO daquela banda passa a usar o passo do canal (ou 0,01 kHz, se nem esse servir), e esse passo fica salvo. O VFO é gravado na hora, mas a flash só é apagada se o conteúdo mudar. Isso vale também durante uma varredura MR (vai a frequência do canal em que ela está). Para copiar o canal inteiro (tons, offset etc.), use **F+1**.
- **F+3 de VFO para MR** vai ao canal gravado com a mesma frequência do VFO, procurando a partir do último canal MR usado (com canais repetidos, MR→VFO→MR volta ao canal de origem). Sem nenhum canal com essa frequência, vai ao último canal MR, como antes.

### 5.2 Teclas sem F

| Tecla | Função |
|---|---|
| **UP / DOWN** | VFO: um passo · MR: próximo canal válido · Scan: muda a direção |
| **MENU** | Confirma a digitação · sem digitação abre o menu · no scan, para no sinal |
| **EXIT** | Apaga dígito · no scan, para e volta ao ponto de partida |
| **PTT** | Transmite · no scan, só para · no modo DTMF, envia a sequência |
| **SIDE1 / SIDE2** | Ações configuradas (padrão: SIDE1 = MONITOR, segurado = SCRAMBLE; SIDE2 = COMPAND RX, segurado = WIDE NARROW) |

### 5.3 Modo DTMF (após **\*** curto)

- Teclas: 0–9, MENU = A, UP = B, DOWN = C, EXIT = D, \* = \*, F = #.
- **SIDE1** apaga um caractere (vazio = sai).
- **PTT** envia. Sai com **EXIT segurado** ou após 8 s sem tecla.
- Não funciona durante scan, em Full Watch ou com faixa de scan ativa.

### 5.4 Durante a transmissão

- Os números e demais teclas enviam o **tom DTMF** correspondente.
- **SIDE2** segurado envia **tom de 1750 Hz** (abertura de repetidora).

### 5.5 PTT ONEPUSH

Com `SetPTT = ONEPUSH`, o primeiro toque no PTT começa a transmitir e o segundo para. A ação **PTT MODE** alterna entre CLASSIC e ONEPUSH só na sessão atual (não salva).

---

## 6. Menu

### 6.1 Navegação

- **MENU** (na tela principal) abre a **tela de categorias**:
  Channels · Scan · Keys · Power · Display · Timers · Audio · Radio · DTMF · Msg · (Service) · All.
- **UP/DOWN** escolhe; **MENU** abre a categoria (ela lembra a última posição); **EXIT** volta.
- **All** é a lista completa na ordem e numeração originais. Digitar um número na tela de categorias vai direto ao item de mesmo número em **All**.
- Dentro de um item: **UP/DOWN** muda o valor, números digitam o valor direto, **MENU** confirma, **EXIT** cancela.
- Itens que apagam ou gravam (Reset, ChSave, ChDele, SetCfg) pedem confirmação com **MENU** de novo.
- Em `RxCTCS` / `RxDCS`, a tecla **\*** procura o tom/código do sinal recebido (só em FM).
- **PTT** funciona dentro do menu (transmite sem sair).
- **Service** só aparece depois de um boot com PTT+SIDE1 (seção 21).

### 6.2 Lista completa de itens (categoria All)

| # | Item | Categoria | | # | Item | Categoria |
|---|---|---|---|---|---|---|
| 1 | Step | Channels | | 43 | RP STE | Radio |
| 2 | Power | Channels | | 44 | 1 Call | Keys |
| 3 | RxDCS | Channels | | 45 | UPCode | DTMF |
| 4 | RxCTCS | Channels | | 46 | DWCode | DTMF |
| 5 | TxDCS | Channels | | 47 | PTT ID | Channels |
| 6 | TxCTCS | Channels | | 48 | D ST | DTMF |
| 7 | TxODir | Channels | | 49 | D Prel | DTMF |
| 8 | TxOffs | Channels | | 50 | VOX | Radio |
| 9 | W/N | Channels | | 51 | RxMode | Radio |
| 10 | Scramb | Channels | | 52 | Sql | Radio |
| 11 | BusyCL | Channels | | 53 | SetPwr | Channels |
| 12 | Compnd | Channels | | 54 | SetPTT | Keys |
| 13 | Mode | Channels | | 55 | SetTOT | Timers |
| 14 | TXLock | Channels | | 56 | SetEOT | Timers |
| 15 | ChList | Channels | | 57 | SetCtr | Display |
| 16 | ChSave | Channels | | 58 | SetInv | Display |
| 17 | ChDele | Channels | | 59 | SetLck | Keys |
| 18 | ChName | Channels | | 60 | SetMet | Display |
| 19 | ScList | Scan | | 61 | SetGUI | Display |
| 20 | ScPri | Scan | | 62 | SetRxA | Audio |
| 21 | PriCh1 | Scan | | 63 | SetRxG | Audio |
| 22 | PriCh2 | Scan | | 64 | SetTmr | Timers |
| 23 | ScnRev | Scan | | 65 | SetOff | Power |
| 24 | F1Shrt | Keys | | 66 | SetNFM | Channels |
| 25 | F1Long | Keys | | 67 | SetVol | Audio |
| 26 | F2Shrt | Keys | | 68 | SetScn | Scan |
| 27 | F2Long | Keys | | 69 | SetCfg | Channels |
| 28 | M Long | Keys | | 70 | CllVol | Audio |
| 29 | KeyLck | Keys | | 71 | MsgRx | Msg |
| 30 | TxTOut | Timers | | 72 | MsgAck | Msg |
| 31 | BatSav | Power | | 73 | MsgBep | Msg |
| 32 | BatTxt | Power | | 74 | MsgLed | Msg |
| 33 | Mic | Audio | | 75 | CllSgn | Msg |
| 34 | MicBar | Audio | | 76 | CryKey | Msg |
| 35 | ChDisp | Display | | 77 | RngRsp | Msg |
| 36 | BLTime | Display | | 78 | F Lock | Service |
| 37 | BLMin | Display | | 79 | 350 En | Service |
| 38 | BLMax | Display | | 80 | BatCal | Service |
| 39 | BLTxRx | Display | | 81 | BatTyp | Service |
| 40 | Beep | Audio | | 82 | SetNav | Service |
| 41 | Roger | Radio | | 83 | Reset | Service |
| 42 | STE | Radio | | | | |

> [!NOTE]
> A categoria **Power** trata de bateria e modo sono. A **potência de TX** (item `Power`) fica em **Channels**.

### Como ler as seções seguintes

Cada categoria começa com uma tabela de consulta rápida. Abaixo dela, cada item é explicado em detalhe:

- **O que faz**: a função do item, em palavras simples.
- **Opções**: o que significa cada valor.
- **Padrão**: o valor depois de um `Reset ALL`. Num rádio já usado, vale o que estiver gravado (a seção 2.3 lista o que muda na primeira instalação).
- **Quando mudar**: uma situação prática.
- **Atenção**: cuidados e itens relacionados.

> [!TIP]
> **Itens de canal × itens globais.** Os itens marcados como *(canal)* valem para o VFO ou canal que está na tela.
> - No modo **MR**, a mudança fica gravada no próprio canal.
> - No modo **VFO**, ela vale só para aquele VFO.
>
> Todos os outros itens são globais e valem para o rádio inteiro.

### 6.3 Channels

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **Step** | 0.01 a 500 kHz (24 passos) | 12.5 kHz | Passo de sintonia *(canal)* |
| **Power** | USER, LOW 1 a LOW 5, MID, HIGH | LOW 1 | Potência de TX *(canal)* |
| **SetPwr** | LOW 1 a HIGH | LOW 1 | Potência usada pelos canais em USER |
| **RxDCS / TxDCS** | OFF, D023N–D754N, D023I–D754I | OFF | Código DCS de RX / TX *(canal)* |
| **RxCTCS / TxCTCS** | OFF, 67.0–254.1 Hz (50 tons) | OFF | Tom CTCSS de RX / TX *(canal)* |
| **TxODir** | OFF, +, − | OFF | Direção do offset de repetidora *(canal)* |
| **TxOffs** | 0 a 999.99999 MHz | 0 | Valor do offset *(canal)* |
| **W/N** | WIDE, NARROW | WIDE | Largura de banda *(canal)* |
| **SetNFM** | NARROW, NARROWER | NARROW | O que "Narrow" significa em FM, no rádio todo |
| **Scramb** | OFF, 2600–3500 Hz, HOP | OFF | Scrambler de voz *(canal)* |
| **BusyCL** | OFF, ON | OFF | Impede TX com o canal ocupado *(canal)* |
| **Compnd** | OFF, TX, RX, TX/RX | OFF | Compressor/expansor de áudio *(canal)* |
| **Mode** | FM, AM, USB | FM | Modulação *(canal)* |
| **TXLock** | OFF, ON | OFF | Bloquear o TX neste canal *(canal)* |
| **PTT ID** | OFF, UP CODE, DOWN CODE, UP+DOWN CODE, APOLLO QUINDAR | OFF | Sinal DTMF ao apertar/soltar o PTT *(canal)* |
| **ChList** | OFF, 01–24, ALL | — | Lista de scan do canal *(canal)* |
| **ChSave** | Canal 1–1024 | — | Grava o VFO num canal |
| **ChDele** | Canal 1–1024 | — | Apaga um canal |
| **ChName** | Até 10 caracteres | — | Nome do canal |
| **SetCfg** | CFG M, CFG 1–4 | banco atual | Banco de configuração do multiboot |

#### `Step`: passo de sintonia *(canal)*

- **O que faz**: define de quanto em quanto a frequência anda quando você usa UP/DOWN no VFO. É também o passo do scan de frequência.
- **Opções**: 24 valores, de 0.01 kHz a 500 kHz. O valor aparece como `12.50kHz`, `25.00kHz` etc.
- **Padrão**: 12.5 kHz.
- **Quando mudar**: em VHF/UHF com canais de 12,5 kHz, mantenha 12.5. Para a faixa aérea (canais de 8,33/25 kHz), use 25 kHz ou 8.33 kHz. Para explorar uma banda depressa, use um passo maior.
- **Atenção**: o passo só afeta a sintonia. Ele não muda a largura de banda (veja `W/N`).

#### `Power`: potência de transmissão *(canal)*

- **O que faz**: escolhe a potência de TX do canal ou VFO atual.
- **Opções**:
  - `LOW 1` (<20 mW), `LOW 2` (125 mW), `LOW 3` (250 mW), `LOW 4` (500 mW), `LOW 5` (1 W), `MID` (2 W), `HIGH` (5 W);
  - `USER` usa o valor definido em `SetPwr`.
  - A segunda linha da tela mostra a potência aproximada.
- **Padrão**: LOW 1.
- **Quando mudar**: use a menor potência que ainda funciona. Para conversar a poucos metros, LOW 1 basta e economiza bateria. Para alcance máximo, use HIGH.
- **Atenção**: na tela principal, uma pequena seta ao lado da potência indica um canal em `USER`. A ação lateral **POWER** (seção 7) também muda este valor.

#### `SetPwr`: potência do modo USER

- **O que faz**: define a potência real de todos os canais que estão em `Power = USER`.
- **Opções**: LOW 1 a HIGH (as mesmas de `Power`, sem USER).
- **Padrão**: LOW 1.
- **Quando mudar**: deixe vários canais em USER e controle a potência de todos de uma vez por aqui. Exemplo: aumentar a potência de um grupo de canais numa saída de campo.

#### `RxDCS` / `TxDCS`: código DCS *(canal)*

- **O que faz**: o DCS é um código digital subaudível.
  - Em **RX**, o squelch só abre quando o sinal recebido traz o código escolhido.
  - Em **TX**, o rádio envia esse código junto com a voz.
- **Opções**: `OFF`; `D023N`…`D754N` (normal); `D023I`…`D754I` (invertido).
- **Padrão**: OFF.
- **Selo no canto**: `NNN/MM` mostra a posição do código na lista completa e na lista homologada. `--` significa que o código não está na lista homologada.
- **Quando mudar**: para usar uma repetidora ou um grupo que exige DCS, ou para não ouvir outros grupos na mesma frequência.
- **Atenção**:
  - Cada sentido (RX ou TX) usa um só tom: escolher um DCS substitui o CTCSS daquele sentido, e vice-versa.
  - Em `RxDCS`, a tecla **\*** procura o código do sinal que está sendo recebido (só em FM). Durante a busca aparece `SCAN`.

#### `RxCTCS` / `TxCTCS`: tom CTCSS *(canal)*

- **O que faz**: o CTCSS é um tom analógico subaudível (67 a 254,1 Hz). Funciona como o DCS:
  - em RX, filtra quem você ouve;
  - em TX, envia o tom para abrir o squelch de repetidoras e de outros rádios.
- **Opções**: `OFF` e 50 tons, de 67.0 a 254.1 Hz.
- **Padrão**: OFF.
- **Selo no canto**: `NN/MM`, com a posição na lista completa e na lista homologada.
- **Quando mudar**: uma repetidora que pede "tom 88,5" precisa de `TxCTCS = 88.5Hz`. Use também `RxCTCS = 88.5Hz` para só ouvir quem envia o mesmo tom.
- **Atenção**: a tecla **\*** em `RxCTCS` procura o tom recebido (só em FM). A busca completa de frequência e tom está na seção 16.

#### `TxODir`: direção do offset *(canal)*

- **O que faz**: diz se a frequência de TX fica acima (`+`) ou abaixo (`−`) da frequência de RX, como as repetidoras exigem.
- **Opções**: `OFF` (simplex: TX = RX), `+`, `−`.
- **Padrão**: OFF.
- **Quando mudar**: uma repetidora em 146,850 MHz com "−600 kHz" precisa de `TxODir = −` e `TxOffs = 0.60000`.
- **Atenção**:
  - Na tela aparece `+` ou `-` quando TX ≠ RX.
  - Digitar uma frequência nova no VFO volta o offset para OFF (seção 5.1). Configure o offset **depois** de digitar a frequência.

#### `TxOffs`: valor do offset *(canal)*

- **O que faz**: define a distância entre a frequência de RX e a de TX.
- **Opções**: 0 a 999.99999 MHz. Digite os números (até 6 dígitos) ou use UP/DOWN.
- **Padrão**: 0.
- **Quando mudar**: junto com `TxODir`. Os valores típicos são 0,6 MHz em 2 m e 5 MHz em 70 cm.

#### `W/N`: largura de banda *(canal)*

- **O que faz**: escolhe entre canal largo (25 kHz) e estreito.
- **Opções**:
  - `WIDE`;
  - `NARROW`: 12,5 kHz, ou 6,25 kHz se `SetNFM = NARROWER`.
- **Padrão**: WIDE.
- **Quando mudar**: use a mesma largura dos outros rádios da conversa. Um rádio em WIDE ouve um sinal NARROW sem distorcer, só mais baixo e com um pouco mais de ruído; um rádio em NARROW distorce um sinal WIDE. Nos canais GMRS/FRS, use NARROW (seção 21.3).
- **Atenção**:
  - A tabela completa de filtros está na seção 13. A ação lateral **WIDE NARROW** troca a largura temporariamente.
  - Num canal com `Scramb = HOP` (em FM), o rádio usa sempre **WIDE** no TX e no RX (as mensagens e o toque do CALLTX saem em Narrow), e a tela mostra `W` (ou `WIDE`, com `SetGUI` TINY). O valor de `W/N` continua gravado e volta a valer quando o HOP é desligado (seção 12.3).

#### `SetNFM`: significado de "Narrow"

- **O que faz**: define, para o rádio todo, se `NARROW` é o Narrow comum (12,5 kHz) ou o Narrower (6,25 kHz, chamado de **N+**).
- **Opções**: `NARROW`, `NARROWER`.
- **Padrão**: NARROW.
- **Quando mudar**: só se o seu grupo usa canais de 6,25 kHz.
- **Atenção**: é um ajuste **global**: afeta todos os canais em NARROW, só em FM. AM e USB têm filtros próprios. N+ não aumenta o alcance (seção 13).

#### `Scramb`: scrambler de voz *(canal)*

- **O que faz**: embaralha a voz para que um rádio comum ouça só um som incompreensível.
- **Opções**:
  - `OFF`;
  - `2600Hz` a `3500Hz` (passos de 100 Hz): scrambler fixo, compatível com outros rádios Quansheng;
  - `HOP`: a portadora muda a cada 500 ms, e o canal opera sempre em WIDE (seção 12). `NO KEY` abaixo dele avisa que não há CryKey: qualquer KLEANFW sem CryKey entende a voz.
- **Padrão**: OFF.
- **Quando mudar**: para conversas reservadas entre rádios configurados igualmente. Os dois lados precisam usar o mesmo valor.
- **Atenção**:
  - Funciona **só em FM**.
  - Ao navegar pelos valores fixos, a prévia toca no áudio.
  - Na tela, aparece um ícone de onda dupla.
  - O HOP **não é criptografia**.
  - A ação lateral **SCRAMBLE** liga e desliga o scrambler sem entrar no menu.

#### `BusyCL`: bloqueio de canal ocupado *(canal)*

- **O que faz**: com `ON`, o PTT não transmite enquanto houver sinal no canal.
- **Opções**: `OFF`, `ON`.
- **Padrão**: OFF.
- **Quando mudar**: em canais compartilhados, para não "pisar" em quem já está falando.
- **Repetidoras**: vale a frequência de RX, que é a saída da repetidora. O offset de TX não interfere. Com `RxCTCS`/`RxDCS` configurado, o bloqueio só age enquanto o código recebido bate.
- **Com dois VFOs na escuta** (`MAIN TX DUAL RX`, `MAIN TX FULL RX`): vale o `BusyCL` do canal de TX, e só bloqueia se o sinal estiver nele (ou em outro VFO na mesma frequência de RX). Um sinal em outro canal não bloqueia o PTT, mesmo que esse canal tenha `BusyCL` em `ON`. Nos modos `RESPOND` o PTT transmite no canal que está recebendo, então vale o `BusyCL` dele.
- Quando o PTT é bloqueado, aparece `BUSY` no VFO e a recepção continua normalmente. Sem `RxCTCS`/`RxDCS`, o bloqueio segue até a repetidora derrubar a portadora, inclusive no tempo de cauda (*hang time*).

#### `Compnd`: compander *(canal)*

- **O que faz**: comprime a voz no TX e a expande no RX. O resultado é menos chiado em sinais fracos.
- **Opções**: `OFF`, `TX` (só comprime), `RX` (só expande), `TX/RX` (os dois).
- **Padrão**: OFF.
- **Quando mudar**: só quando **todos** os rádios da conversa usam o compander. Se só um lado usar, o áudio fica com volume irregular.
- **Atenção**: com o compander de RX ligado, `SetRxG` fica fixo em `ON (COMPND)`. A tela principal não mostra ícone de compander.
- **Atalho**: a ação lateral **COMPANDER RX** liga e desliga só a parte de RX (o expansor) do canal atual, sem gravar. O menu `Compnd` mostra o valor em uso (por exemplo, `OFF` com o atalho ligado aparece como `RX`), mas o valor gravado no canal não muda: trocar de canal ou de banda no VFO, mexer no `Compnd` ou desligar o rádio volta ao valor gravado. O TX continua como está no `Compnd`. Em Cross Band, assim como o menu `Compnd`, o atalho age no VFO de TX.

#### `Mode`: modulação *(canal)*

- **O que faz**: escolhe como o sinal é demodulado.
- **Opções**:
  - `FM`: rádios portáteis, repetidoras, PMR;
  - `AM`: faixa aérea;
  - `USB`: banda lateral superior.
- **Padrão**: FM.
- **Quando mudar**: para ouvir aviação (AM, 118–137 MHz) ou sinais em SSB.
- **Atenção**: só há TX em **FM**. Em AM/USB o PTT mostra `TX DISABLE`. Scrambler, Messenger, HOP e CTCSS/DCS também exigem FM: em AM/USB, onde a tela mostra o tom (`SetGUI` TINY, ou CLASSIC em MAIN ONLY), ela mostra o passo; o tom gravado volta a valer (e a aparecer) em FM. A ação lateral **MODE** alterna FM → AM → USB.

#### `TXLock`: bloquear o TX *(canal)*

- **O que faz**:
  - `ON`: proíbe qualquer TX neste canal (voz, Messenger, Range Check e apps), mesmo dentro do plano `F Lock` (seção 21).
  - `OFF`: o canal transmite se a frequência estiver dentro do plano `F Lock`.
- **Opções**: `OFF`, `ON`. Se a frequência de TX está fora do plano, o item mostra `Outside F Lock Plan`: ali o TX fica bloqueado de qualquer jeito.
- **Padrão**: OFF.
- **Quando mudar**: para impedir TX acidental num canal só de escuta.
- **Atenção**: o `F Lock` sempre vale; `TXLock` só pode bloquear mais, nunca liberar. Ao atualizar de KLEANFW 0.4.0 ou anterior (ou de outro firmware), o primeiro boot desliga o TXLock de todos os canais e VFOs, porque lá `ON` queria dizer "respeitar o F Lock". Um cadeado na tela principal indica um canal com TX bloqueado. Você é responsável por respeitar as normas.

#### `PTT ID`: identificação DTMF *(canal)*

- **O que faz**: envia um código DTMF ao apertar e/ou ao soltar o PTT. Os códigos são `UPCode` e `DWCode` (seção 6.11).
- **Opções**:
  - `OFF`;
  - `UP CODE`: ao apertar;
  - `DOWN CODE`: ao soltar;
  - `UP+DOWN CODE`: nos dois momentos;
  - `APOLLO QUINDAR`: bipes no estilo da NASA.
- **Padrão**: OFF.
- **Quando mudar**: quando um sistema de despacho ou de repetidora pede identificação DTMF, ou por estilo (Quindar).

#### `ChList`: lista de scan do canal *(canal)*

- **O que faz**: define em qual lista de scan o canal de memória entra.
- **Opções**: `OFF` (fora de todas as listas), `01`–`24` (mostra o nome da lista entre parênteses se ela tiver nome), `ALL`.
- **Padrão**: depende de como o canal foi gravado.
- **Quando mudar**: para separar grupos de canais (lista 1 para repetidoras, lista 2 para PMR, etc.) e escaneá-los separadamente com `ScList`.
- **Atenção**: na tela principal, o canto superior direito mostra a lista do canal (`ALL`, `OFF`, número ou nome; `EX` = excluído do scan). Veja a seção 8.4.

#### `ChSave`: gravar canal

- **O que faz**: grava o VFO atual (frequência, tons, offset, potência, largura…) num canal de memória.
- **Opções**: canal 1–1024. Canais ocupados mostram o nome e a frequência.
- **Quando usar**: depois de configurar uma frequência no VFO, para tê-la sempre à mão no modo MR.
- **Atenção**: gravar por cima de um canal ocupado substitui o conteúdo. O rádio pede `SURE?`; confirme com **MENU**.

#### `ChDele`: apagar canal

- **O que faz**: apaga um canal de memória.
- **Opções**: canal 1–1024.
- **Atenção**: não há como desfazer. O rádio pede `SURE?`.

#### `ChName`: nome do canal

- **O que faz**: dá um nome de até 10 caracteres ao canal, para mostrar com `ChDisp = NAME`.
- **Como usar**: escolha o canal, aperte **MENU** para editar com o editor de texto (seção 23) e **MENU** de novo para salvar.
- **Exemplo**: `REP CENTRO`, `PMR 1`.

#### `SetCfg`: banco de configuração

- **O que faz**: associa o slot do multiboot a outro banco de configurações. Cada banco guarda seus próprios ajustes, a configuração e os rascunhos do Messenger, a CryKey e os nomes de FM (seção 20.1).
- **Opções**: `CFG M` (principal), `CFG 1`–`CFG 4`.
- **Padrão**: o banco em uso.
- **Quando mudar**: para alternar entre perfis de configuração, por exemplo "trabalho" e "radioamador".
- **Atenção**: pede confirmação e **reinicia o rádio**.

### 6.4 Scan

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **ScList** | 01–24, ALL | 01 | Lista usada pelo scan de memória |
| **ScPri** | OFF, ON | ON | Scan de prioridade |
| **PriCh1 / PriCh2** | Canal 1–1024, None | 1024 (146.520 MHz) / — | Canais prioritários |
| **ScnRev** | STOP · CARRIER 0,25–20 s · TIMEOUT 5 s–2 min | CARRIER 3,5 s | Como o scan retoma |
| **SetScn** | NORMAL, FAST | FAST | Velocidade do scan |

#### `ScList`: lista de scan

- **O que faz**: escolhe qual lista o scan de memória percorre.
- **Opções**: `01`–`24` (com o nome entre parênteses, se houver) ou `ALL` (todos os canais com lista atribuída).
- **Padrão**: 01.
- **Quando mudar**: para escanear só um grupo de canais (veja `ChList`).
- **Atenção**: durante o scan de memória, a ação **SCAN** troca de lista sem parar. A lista ativa aparece na barra de status.

#### `ScPri`: scan de prioridade

- **O que faz**: com `ON`, o scan volta periodicamente aos canais `PriCh1`/`PriCh2`, para não perder o que acontece neles.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON (também gravado na primeira instalação vinda de outro firmware).
- **Quando mudar**: desligue se você não usa canais prioritários e quer um scan contínuo.
- **Atenção**: com prioridade ligada, aparece um `+` após o nome da lista na barra de status. As idas a `PriCh1`/`PriCh2` não aparecem na tela: ela continua no canal da lista até haver sinal ou mensagem num canal prioritário (seção 8.3).

#### `PriCh1` / `PriCh2`: canais prioritários

- **O que faz**: define os dois canais vigiados com prioridade durante o scan.
- **Opções**: canal 1–1024 ou `None`.
- **Padrão**: na primeira instalação (vindo do firmware original ou de outro firmware) e depois de `Reset ALL`, o rádio cria o canal 1024 com 146.520 MHz (FM, Wide, potência HIGH, sem nome) e o põe em `PriCh1`. Se o canal 1024 já estiver em uso, ele é mantido e `PriCh1` não muda. `PriCh2` fica `None`. Ao atualizar um KLEANFW, nada disso muda.
- **Quando mudar**: coloque o canal principal do seu grupo, ou um canal de emergência.
- **Atenção**: nos modos **Full Watch** (seção 18), estes canais viram os canais C e D, escutados junto com A e B.

#### `ScnRev`: retomada do scan

- **O que faz**: define o que o scan faz quando para num sinal.
- **Opções**:
  - `STOP`: para no sinal e fica ali;
  - `CARRIER`: espera o sinal sumir e retoma após o tempo escolhido (0,25 a 20 s);
  - `TIMEOUT`: retoma após o tempo escolhido (5 s a 2 min), mesmo que o sinal continue.
- **Padrão**: CARRIER 3,5 s.
- **Quando mudar**: `STOP` para não perder o primeiro sinal achado; `TIMEOUT` para não ficar preso num canal com transmissão contínua.

#### `SetScn`: velocidade do scan

- **O que faz**: escolhe entre a varredura normal e uma mais rápida.
- **Opções**: `NORMAL`, `FAST`.
- **Padrão**: FAST.
- **Quando mudar**: `FAST` percorre listas grandes mais depressa. Em `NORMAL`, sinais curtos ou fracos têm um pouco mais de chance de ser detectados.

### 6.5 Keys

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **F1Shrt / F1Long** | Ações (seção 7) | MONITOR / SCRAMBLE | SIDE1 curto / segurado |
| **F2Shrt / F2Long** | Ações (seção 7) | COMPAND RX / WIDE NARROW | SIDE2 curto / segurado |
| **M Long** | Ações (seção 7) | MODE | MENU segurado |
| **KeyLck** | OFF, 15 s a 10 min | OFF | Bloqueio automático do teclado |
| **SetLck** | KEYS, KEYS+PTT | KEYS+PTT | O que o bloqueio trava |
| **SetPTT** | CLASSIC, ONEPUSH | CLASSIC | Modo do PTT |
| **1 Call** | Canal 1–1024 | — | Canal de acesso rápido |

#### `F1Shrt` / `F1Long` / `F2Shrt` / `F2Long`: botões laterais

- **O que faz**: define a função de cada botão lateral, com toque curto (`Shrt`) ou segurado (`Long`).
  - `F1` = **SIDE1**, o botão de cima.
  - `F2` = **SIDE2**, o botão de baixo.
- **Opções**: a lista de ações da seção 7 (MONITOR, SCAN, POWER, MESSENGER, HEARD, CALLTX, SCRAMBLE, COMPANDER RX…).
- **Padrão**: F1Shrt = MONITOR, F1Long = SCRAMBLE, F2Shrt = COMPAND RX, F2Long = WIDE NARROW.
- **Quando mudar**: coloque nos botões o que você mais usa. Exemplos: `F2Shrt = MESSENGER`, para abrir o Messenger sem passar pelo menu; `F2Long = HEARD`, para abrir a lista HEARD, que não tem atalho no teclado.

#### `M Long`: MENU segurado

- **O que faz**: define uma ação para quando você segura a tecla **MENU** na tela principal.
- **Opções**: as mesmas ações da seção 7.
- **Padrão**: MODE.
- **Quando mudar**: para ganhar mais um atalho além dos botões laterais.

#### `KeyLck`: bloqueio automático

- **O que faz**: bloqueia o teclado sozinho depois de um tempo sem uso.
- **Opções**: `OFF` ou de 15 s a 10 min, em passos de 15 s.
- **Padrão**: OFF.
- **Quando mudar**: para evitar toques acidentais com o rádio no bolso ou no cinto.
- **Atenção**: para desbloquear, segure **F** (seção 24.1).

#### `SetLck`: o que o bloqueio trava

- **O que faz**: define se o bloqueio do teclado também trava o PTT.
- **Opções**: `KEYS` (só as teclas; o PTT continua funcionando), `KEYS+PTT` (teclas e PTT).
- **Padrão**: KEYS+PTT.
- **Quando mudar**: use `KEYS` se você quer bloquear o teclado e ainda poder transmitir.

#### `SetPTT`: modo do PTT

- **O que faz**:
  - `CLASSIC`: transmite enquanto o PTT está apertado.
  - `ONEPUSH`: um toque começa a transmissão e outro toque termina.
- **Opções**: `CLASSIC`, `ONEPUSH`.
- **Padrão**: CLASSIC.
- **Quando mudar**: `ONEPUSH` ajuda em falas longas. Cuidado para não esquecer o rádio transmitindo: o `TxTOut` continua valendo (seção 5.5).

#### `1 Call`: canal de acesso rápido

- **O que faz**: define o canal que é aberto ao segurar a tecla **9**.
- **Opções**: canal 1–1024.
- **Quando mudar**: coloque o canal que você mais precisa alcançar depressa (chamada, emergência).

### 6.6 Power (bateria e sono)

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **BatSav** | OFF, 1:1 a 1:5 | 1:4 | Economia de bateria no RX |
| **BatTxt** | NONE, VOLTAGE, PERCENT | PERCENT | Texto da bateria na barra de status |
| **SetOff** | OFF, 1 min a 2 h | 1 h | Modo sono após inatividade |

#### `BatSav`: economia de bateria

- **O que faz**: quando não há sinal, o receptor alterna entre períodos ligado e desligado para gastar menos.
- **Opções**: `OFF` ou a proporção `1:1` a `1:5`. Quanto maior o segundo número, mais tempo o receptor dorme e mais bateria economiza.
- **Padrão**: 1:4.
- **Quando mudar**: `OFF` ou `1:1` quando o início das transmissões não pode ser perdido (o receptor dormindo pode cortar a primeira sílaba). Valores altos servem para escuta longa.
- **Atenção**: durante o sono do receptor aparece um ícone na barra de status.
- **Atenção**: enquanto o **HOP** está ativo (seção 12.3: canal em escuta ou de TX em HOP; com Dual/Full Watch, também o VFO A ou B), o BatSav fica suspenso, como em `OFF`, para não perder o burst de ~0,2 s do início do câmbio, inclusive com a tela apagada pelo `SetOff`. Em Cross Band isso vale também com só o canal de TX em HOP. Nos outros casos a economia funciona normalmente.

#### `BatTxt`: texto da bateria

- **O que faz**: escolhe o que aparece ao lado do ícone da bateria.
- **Opções**: `NONE` (só o ícone), `VOLTAGE` (ex. `4.12`), `PERCENT` (ex. `85%`).
- **Padrão**: PERCENT.
- **Atenção**: a porcentagem depende do tipo de bateria configurado em `BatTyp` (Service).

#### `SetOff`: modo sono

- **O que faz**: depois do tempo escolhido sem uso, a tela e a luz se apagam e o LED vermelho pisca.
- **Opções**: `OFF` ou de 1 min a 2 h.
- **Padrão**: 1 h.
- **Quando mudar**: tempos menores economizam bateria quando você esquece o rádio ligado.
- **Atenção**: o rádio **não** desliga. Qualquer tecla acorda a tela.

### 6.7 Display

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **ChDisp** | FREQ, CHANNEL NUMBER, NAME, NAME+FREQ | NAME+FREQ | Como os canais aparecem |
| **BLTime** | OFF, 5 s a 5 min, ON | 1 min | Tempo da luz de fundo |
| **BLMin** | 0–9 | 0 | Brilho com a luz "apagada" |
| **BLMax** | 1–10 | 1 | Brilho com a luz acesa |
| **BLTxRx** | OFF, TX, RX, TX/RX | TX/RX | Acende a luz em TX/RX |
| **SetCtr** | 1–15 | 10 | Contraste do LCD |
| **SetInv** | OFF, ON | OFF | Inverte as cores do LCD |
| **SetMet** | TINY, CLASSIC | CLASSIC | Estilo do S-meter |
| **SetGUI** | TINY, CLASSIC | TINY | Estilo da tela principal |

#### `ChDisp`: exibição dos canais

- **O que faz**: define o que a tela principal mostra para um canal de memória.
- **Opções**:
  - `FREQ`: a frequência;
  - `CHANNEL NUMBER`: só o número;
  - `NAME`: o nome (ou `CH-xxxx`, se o canal não tiver nome);
  - `NAME + FREQ`: o nome (ou `CH-xxxx`) em cima e a frequência em baixo.
- **Padrão**: NAME + FREQ.
- **Quando mudar**: `NAME` ou `NAME + FREQ` quando seus canais têm nomes (`ChName` ou CHIRP).
- Em qualquer `RxMode`, o nome (ou a frequência) do VFO com atividade aparece numa caixa com borda contínua e o interior invertido (texto claro sobre fundo escuro); veja a seção 18.
- A seta do VFO selecionado fica colada antes do nome, do `CH-xxxx` ou da frequência. Durante a recepção, a marca do VFO que recebe pisca com a seta vazada ▹: no VFO selecionado ela alterna entre ▸ e ▹; no outro VFO, entre ▹ e nada. Em `NAME + FREQ` com dois VFOs na tela, os nomes dos dois VFOs aparecem em negrito.

#### `BLTime`: tempo da luz de fundo

- **O que faz**: define quanto tempo a luz fica acesa depois da última tecla.
- **Opções**: `OFF` (sempre no brilho mínimo), de 5 s a 5 min (em passos de 5 s), `ON` (sempre acesa).
- **Padrão**: 1 min.
- **Quando mudar**: tempos curtos economizam bateria. `ON` serve para uso noturno contínuo.

#### `BLMin` / `BLMax`: brilho mínimo e máximo

- **O que faz**:
  - `BLMax` é o brilho com a luz acesa.
  - `BLMin` é o brilho que fica quando o tempo de `BLTime` acaba.
- **Opções**: `BLMin` de 0 a 9; `BLMax` de 1 a 10. O `BLMin` sempre fica abaixo do `BLMax`: se preciso, mudar um muda o outro.
- **Padrão**: BLMin = 0 (luz apagada), BLMax = 1 (o nível mais fraco).
- **Quando mudar**: aumente o `BLMax` se a tela estiver difícil de ler. `BLMin = 1` ou `2` deixa a tela legível no escuro sem gastar muito.
- **Atenção**: o novo brilho aparece na hora, enquanto você ajusta.

#### `BLTxRx`: luz em TX/RX

- **O que faz**: acende a luz automaticamente quando o rádio transmite e/ou recebe.
- **Opções**: `OFF`, `TX`, `RX`, `TX/RX`.
- **Padrão**: TX/RX.
- **Quando mudar**: `OFF` economiza bateria em escuta longa. `RX` ajuda a ver quem está falando.

#### `SetCtr`: contraste

- **O que faz**: ajusta o contraste do LCD.
- **Opções**: 1 a 15. A tela muda na hora, enquanto você ajusta.
- **Padrão**: 10 na primeira instalação e depois de `Reset ALL`. Ao atualizar um KLEANFW, o valor gravado é mantido: um rádio que já o usava pode estar em 15, o padrão anterior.
- **Quando mudar**: se a tela parecer apagada ou escura demais, ou se o ângulo de visão estiver ruim.

#### `SetInv`: cores invertidas

- **O que faz**: troca o fundo claro com letras escuras por fundo escuro com letras claras.
- **Opções**: `OFF`, `ON`.
- **Padrão**: OFF. Também volta a OFF quando você atualiza o firmware.
- **Quando mudar**: por gosto pessoal, ou para uso noturno.

#### `SetMet`: estilo do S-meter

- **O que faz**: escolhe o desenho das barras de sinal durante a recepção e da barra do microfone (`MicBar`) durante a transmissão. Só o desenho muda; a posição das barras é a mesma.
- **Opções**: `TINY` (barras baixas, todas da mesma altura), `CLASSIC` (barras que crescem de altura, até 6 px).
- **Padrão**: CLASSIC.
- **Atenção**: em AM, o medidor e a seta de RX da tela principal são atualizados a cada 2 s, e não a cada 0,5 s, para reduzir cliques no áudio de sinais fracos.

#### `SetGUI`: estilo da tela principal

- **O que faz**: escolhe a fonte da linha de informações do VFO (modulação, tom, potência, largura).
- **Opções**:
  - `TINY`: fonte 3x5 com textos longos, como `LOW1` e `NAR+`. Mostra o valor do tom (ou o passo, sem tom) em todos os RxModes;
  - `CLASSIC`: fonte maior com textos curtos, como `L1` e `N+`. Com dois VFOs na tela, mostra só o tipo do tom (`CT`/`DC`), sem o valor nem o passo; no modo MAIN ONLY, o tom e o passo aparecem na linha de baixo.
- **Padrão**: TINY.
- **Também muda**: o valor do sinal na recepção (`-93 dBm` na fonte 3x5 no TINY, `-93` na fonte maior no CLASSIC).
- **Atenção**: a seção 13 mostra como a largura de banda aparece em cada estilo. No TX, o VFO que transmite mostra a modulação (`FM`/`AM`/`USB`) como no RX, e a potência continua em texto (`L1`…`H` / `LOW1`…`HIGH`), com a seta `USER` também no TINY.

### 6.8 Timers

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **TxTOut** | 30 s a 15 min | 1 min | Limite de tempo de transmissão |
| **SetTOT** | OFF, SOUND, VISUAL, ALL | OFF | Aviso de fim do tempo de TX |
| **SetEOT** | OFF, SOUND, VISUAL, ALL | OFF | Aviso de fim de recepção |
| **SetTmr** | OFF, ON | OFF | Cronômetro de RX/TX na barra de status |

#### `TxTOut`: tempo máximo de TX

- **O que faz**: corta a transmissão automaticamente depois do tempo escolhido. Protege o rádio, a bateria e o canal (PTT preso, ONEPUSH esquecido).
- **Opções**: de 30 s a 15 min, em passos de 5 s.
- **Padrão**: 1 min.
- **Quando mudar**: aumente se você precisa de falas longas. Diminua em canais movimentados.

#### `SetTOT`: aviso de fim do tempo de TX

- **O que faz**: avisa quando o `TxTOut` está acabando.
- **Opções**: `OFF`, `SOUND` (bipes cada vez mais agudos), `VISUAL` (a luz da tela pisca; com `BLTime = OFF`, pisca a lanterna), `ALL` (os dois).
- **Padrão**: OFF.
- **Quando mudar**: ligue se você costuma falar perto do limite e não quer ser cortado de surpresa.

#### `SetEOT`: aviso de fim de recepção

- **O que faz**: avisa quando o outro lado termina de falar.
- **Opções**: `OFF`, `SOUND` (bipe), `VISUAL` (pisca o LED verde), `ALL` (os dois).
- **Padrão**: OFF.
- **Quando mudar**: ajuda a saber a hora de responder, principalmente quando o outro rádio não manda Roger.

#### `SetTmr`: cronômetro de RX/TX

- Na barra de status, o cronômetro mostra o tempo decorrido em RX e o tempo restante até o limite de `TxTOut` em TX, em minutos e segundos (`MM:SS`).
- **Opções**: `OFF`, `ON`.
- **Padrão**: OFF.
- **Atenção**: durante RX/TX, o cronômetro ocupa o lugar dos indicadores do canto esquerdo.

### 6.9 Audio

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **Mic** | +1.5 a +31.5 dB (9 níveis) | +16.0 dB | Ganho do microfone |
| **MicBar** | OFF, ON | ON | Barra de áudio do microfone no TX |
| **Beep** | OFF, ON | OFF | Bipe das teclas |
| **SetVol** | OFF, 01–63 | 58 | Volume de RX |
| **SetRxA** | FM: FLAT, CLEAN, MID, BOOST, MAX · AM e USB: SHARP, STOCK, OPEN, SOFT | FLAT / SOFT | Perfil de áudio de RX |
| **SetRxG** | OFF, ON | ON | Gate de áudio de RX |
| **CllVol** | LOW, HIGH | HIGH | Nível do tom do CALLTX |

#### `Mic`: ganho do microfone

- **O que faz**: define a sensibilidade do microfone.
- **Opções**: 9 níveis, de +1.5 dB a +31.5 dB. Uma barra mostra o nível escolhido.
- **Padrão**: +16.0 dB.
- **Quando mudar**: se dizem que sua voz está baixa, aumente. Se está estourada ou com muito ruído de fundo, diminua. Ajuste falando a uns 5 cm do rádio.

#### `MicBar`: barra do microfone

- **O que faz**: mostra na linha central da tela uma barra com o nível da sua voz durante o TX.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Quando mudar**: deixe ligado para conferir se você está falando alto o bastante.

#### `Beep`: bipe das teclas

- **O que faz**: liga ou desliga o bipe de confirmação das teclas.
- **Opções**: `OFF`, `ON`.
- **Padrão**: OFF.
- **Atenção**: com `OFF`, também ficam mudos o bipe duplo de "ação recusada" (por exemplo, SCRAMBLE num canal AM) e o de bateria fraca; o ícone da bateria continua piscando. Os avisos com ajuste próprio (`SetTOT`, `SetEOT` e `MsgBeep`) continuam tocando. Com `ON`, o rádio não lê o teclado durante o bipe (cerca de 0,2 s): uma tecla apertada e solta nesse intervalo se perde.

#### `SetVol`: volume de RX

- **O que faz**: define o ganho de áudio do receptor, independente do botão de volume.
- **Opções**: `OFF` ou de 01 a 63.
- **Padrão**: 58.
- **Quando mudar**: diminua se o áudio distorce mesmo com o botão baixo. Aumente se, com o botão no máximo, ainda está baixo.
- **Atenção**: o novo volume vale quando você confirma com **MENU**.

#### `SetRxA`: perfil de áudio de RX

- **O que faz**: aplica uma "equalização" ao áudio recebido. As opções dependem da modulação do VFO atual, que aparece no selo do canto.
- **Opções**:
  - FM: `FLAT` (sem alteração), `CLEAN` (menos chiado), `MID`, `BOOST` (mais presença), `MAX`.
  - AM e USB: `SHARP` (corta os graves, som mais claro e mais chiado), `STOCK` (mantém os graves e corta acima de 3 kHz), `OPEN` (experimental), `SOFT` (o ajuste do firmware original do UV-K1: menos chiado e voz mais abafada).
- **Padrão**: FLAT (FM) e SOFT (AM e USB).
- **Quando mudar**: `CLEAN` em sinais com muito chiado; `BOOST`/`MAX` em ambientes barulhentos.
- **Atenção**:
  - AM e USB dividem a mesma escolha: mudar o perfil em um muda no outro.
  - Durante a recepção, o nome do perfil aparece no lugar de `RX`. A ação lateral **RxA** avança o perfil.

#### `SetRxG`: gate de áudio de RX

- **O que faz**: o gate do BK4829 corta o áudio entre as palavras, quando não há modulação.
- **Opções**:
  - `ON`: mais silêncio entre as palavras;
  - `OFF`: deixa passar modulação fraca, mas com mais chiado.
- **Padrão**: ON.
- **Quando mudar**: `OFF` se o início ou o fim das palavras de quem fala baixo estão sumindo.
- **Atenção**: com o compander de RX ligado (`Compnd = RX` ou `TX/RX`), o item fica fixo em `ON (COMPND)`.

#### `CllVol`: nível do CALLTX

- **O que faz**: define a intensidade do tom de chamada transmitido.
- **Opções**: `LOW`, `HIGH`.
- **Padrão**: HIGH.
- **Quando mudar**: use `LOW` se o tom chega estourado no outro rádio.

### 6.10 Radio

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **Sql** | 0–9 | 1 | Nível de squelch |
| **STE** | OFF, ON | ON | Elimina a cauda do squelch |
| **RP STE** | OFF, 1–10 × 100 ms | OFF | Elimina a cauda da repetidora |
| **Roger** | OFF, ROGER, MDC | OFF | Sinal de fim de TX |
| **VOX** | OFF, 1–10 | OFF | Transmissão ativada por voz |
| **RxMode** | 6 modos (seção 18) | MAIN TX FULL RX | Modo de recepção |

#### `Sql`: squelch

- **O que faz**: o squelch silencia o alto-falante quando não há sinal. O número define a força mínima de sinal para o áudio abrir.
- **Opções**: 0 (sempre aberto, só chiado) a 9 (só sinais fortes).
- **Padrão**: 1.
- **Quando mudar**: aumente se o rádio abre sozinho com ruído. Diminua para ouvir sinais fracos e distantes.
- **Atenção**: ao ajustar, a tela principal mostra `SQL n` por alguns instantes. A ação **MONITOR** abre o squelch na hora.

#### `STE`: eliminação da cauda do squelch

- **O que faz**: remove o "chiado" curto que se ouve quando o outro rádio solta o PTT.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Atenção**: só funciona por completo quando o outro rádio também usa STE ou tom subaudível.
- **Detecção falsa**: numa repetidora, o rádio pode confundir o tom subaudível ou a voz com o aviso de fim de transmissão. Aí o áudio corta e o LED verde apaga por um instante, mesmo com sinal forte, e o som sai picotado. Nesses canais deixe `STE` em OFF; para a cauda da repetidora use `RP STE`.
- **Num canal HOP**: o aviso de fim de transmissão sai mesmo com `STE` OFF, porque é ele que encerra a sessão em quem escuta (seção 12.3). O `STE` decide só se o seu rádio corta o áudio ao receber o aviso.

#### `RP STE`: cauda da repetidora

- **O que faz**: é a mesma ideia do `STE`, para o chiado que a **repetidora** deixa depois de cada fala.
- **Opções**: `OFF` ou de 1 a 10 × 100 ms.
- **Padrão**: OFF.
- **Quando mudar**: ao usar uma repetidora com cauda longa. Comece em 3–5 e ajuste.

#### `Roger`: sinal de fim de transmissão

- **O que faz**: envia um som curto quando você solta o PTT, para avisar que terminou.
- **Opções**: `OFF`, `ROGER` (bipe curto de duas notas, 1047 e 1319 Hz), `MDC` (rajada no estilo MDC-1200). Ao navegar pelos valores, o som toca como prévia.
- **Padrão**: OFF.
- **Atenção**: canais com a política **No Roger** (seção 22) não enviam o sinal. Um ícone de nota musical mostra onde ele está ativo.

#### `VOX`: transmissão por voz

- **O que faz**: transmite sozinho quando você fala, sem apertar o PTT.
- **Opções**: `OFF` ou um nível de 1 a 10, que define o volume de voz que dispara o TX. Os limites vêm da calibração do rádio.
- **Padrão**: OFF.
- **Quando mudar**: uso com as mãos ocupadas e fone com microfone. Teste alguns níveis até achar um que dispara com a sua voz e não com o ruído do ambiente.
- **Atenção**:
  - Com o VOX ligado aparece `VOX` na barra de status. A ação **VOX** (ou segurar 7) liga e desliga.
  - Com o menu aberto o VOX não transmite, e volta cerca de 0,8 s depois de sair do menu. O PTT continua funcionando dentro do menu.
  - Enquanto o **HOP** está ativo (seção 12.3), o rádio desliga o VOX e grava `OFF`: com VOX ligado o receptor não lê o burst do HOP. Nesse tempo o menu e a ação **VOX** dão bipe duplo (mudo com `Beep` OFF). Ao sair do HOP o VOX continua `OFF`; religue se quiser.

#### `RxMode`: modo de recepção

- **O que faz**: define se o rádio escuta só o VFO principal ou vários canais ao mesmo tempo, e em qual deles transmite.
- **Opções**: `MAIN ONLY`, `DUAL RX RESPOND`, `CROSS BAND`, `MAIN TX DUAL RX`, `FULL RX RESPOND`, `MAIN TX FULL RX`. A explicação de cada modo está na seção 18.
- **Padrão**: MAIN TX FULL RX na primeira instalação e depois de `Reset ALL`. Ao atualizar um KLEANFW, o modo escolhido é mantido.
- **Quando mudar**:
  - `MAIN ONLY` para focar num canal;
  - `DUAL`/`FULL` para vigiar 2 a 4 canais;
  - `CROSS BAND` para receber num VFO e transmitir no outro.
- **Atenção**: as ações **RX MODE** e **MAIN ONLY** mudam este valor pelo botão.

### 6.11 DTMF

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **UPCode / DWCode** | Só leitura no rádio | 12345 / 54321 | Códigos do PTT ID |
| **D ST** | OFF, ON | ON | Ouvir os tons DTMF enviados |
| **D Prel** | 200–990 ms | 300 ms | Pré-carga antes do DTMF |

#### `UPCode` / `DWCode`: códigos DTMF do PTT ID

- **O que faz**: são os códigos enviados pelo `PTT ID` (seção 6.3).
  - `UPCode` sai ao apertar o PTT.
  - `DWCode` sai ao soltar.
- **Opções**: no rádio, só para ver (até 16 dígitos, em duas linhas). Edite pelo CHIRP.
- **Padrão**: 12345 / 54321.

#### `D ST`: tom lateral DTMF

- **O que faz**: com `ON`, você ouve no alto-falante os tons DTMF que o rádio está enviando.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Quando mudar**: `OFF` para transmitir DTMF em silêncio.

#### `D Prel`: pré-carga do DTMF

- **O que faz**: define quanto tempo o rádio transmite antes de começar os tons DTMF. Isso dá tempo para a repetidora ou o receptor abrir.
- **Opções**: de 200 a 990 ms, em passos de 10 ms. O rádio nunca espera menos de 200 ms.
- **Padrão**: 300 ms.
- **Quando mudar**: aumente se o outro lado perde o primeiro dígito.

### 6.12 Msg (Messenger)

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **MsgRx** | OFF, ON | ON | Recepção de mensagens |
| **MsgAck** | OFF, ON | OFF | Confirmação de entrega |
| **MsgBep** | OFF, ON | ON | Alerta sonoro do Messenger |
| **MsgLed** | OFF, GREEN, YELLOW | GREEN | LED de mensagem não lida |
| **CllSgn** | Até 6 caracteres | UVK1 | Indicativo da estação |
| **CryKey** | Até 10 caracteres | vazio (`--`) | Frase-senha do HOP e do Messenger cifrado |
| **RngRsp** | OFF, ON | ON | Resposta automática a PING |

#### `MsgRx`: recepção de mensagens

- **O que faz**: liga o receptor de pacotes FSK do Messenger.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Quando mudar**: desligue só se você nunca usa o Messenger e quer o rádio 100% dedicado à voz.
- **Atenção**:
  - Também é necessário para receber ACK, para responder PING (PONG) e para o **HOP** no RX. Com `OFF`, nada disso funciona.
  - Enquanto o **HOP** está ativo (seção 12.3), o rádio liga o MsgRx e grava `ON`; o menu dá bipe duplo (mudo com `Beep` OFF) em vez de deixar desligar. Ao sair do HOP o MsgRx continua `ON`: o rádio volta a receber mensagens e, com `MsgAck` ou `RngRsp` ON, a responder ACK e PONG em qualquer canal. Desligue de novo se quiser.

#### `MsgAck`: confirmação de entrega

- **O que faz**: com `ON`, cada mensagem enviada pede um ACK ao destinatário. A lista **SENT** mostra `+` (entregue) ou `x` (falhou).
- **Opções**: `OFF`, `ON`.
- **Padrão**: **OFF**.
- **Quando mudar**: ligue quando é importante saber se a mensagem chegou.
- **Atenção**: o ACK é mais uma transmissão curta, de quem recebe. Ele ocupa o canal um pouco mais. Veja a seção 9.4.

#### `MsgBep`: alerta sonoro

- **O que faz**: toca um alerta quando chega uma mensagem, quando chega um ACK e no resultado do Range Check.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.

#### `MsgLed`: LED de mensagem

- **O que faz**: faz o LED piscar enquanto houver mensagem não lida.
- **Opções**: `OFF`, `GREEN`, `YELLOW`.
- **Padrão**: GREEN.
- **Atenção**: na barra de status, um envelope também indica mensagem não lida.

#### `CllSgn`: indicativo

- **O que faz**: é o nome da sua estação nas mensagens, nos ACK e no HEARD. Os apps APRS também o usam.
- **Opções**: até 6 caracteres, guardados em maiúsculas. Edite com o editor de texto (seção 23).
- **Padrão**: UVK1.
- **Quando mudar**: logo no primeiro uso. Use seu indicativo de radioamador ou um apelido curto e único no grupo.
- **Atenção**: cada banco de configuração do multiboot guarda o seu.

#### `CryKey`: frase-senha

- **O que faz**: é a senha compartilhada do HOP e das mensagens cifradas do Messenger (seção 11).
- **Opções**: até 10 caracteres. Maiúsculas e minúsculas são diferentes.
- **Padrão**: vazia (`--`).
- **Quando mudar**: combine a mesma frase com todos os rádios do grupo e digite exatamente igual em cada um.
- **Atenção**: só é gravada quando muda, e cada banco do multiboot guarda a sua. Ela aparece na tela do menu: não deixe o rádio à vista de terceiros enquanto edita.

#### `RngRsp`: resposta ao PING

- **O que faz**: com `ON`, o rádio responde sozinho (PONG) aos PINGs do Range Check de outras estações.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Quando mudar**: desligue se você não quer que seu rádio transmita sem você apertar o PTT.
- **Atenção**: veja a seção 10.

### 6.13 Service (oculto)

Itens de manutenção, visíveis só depois de um boot com PTT+SIDE1. A explicação de cada um está na seção 21.2.


---

## 7. Ações das teclas laterais

Configure em **Keys → F1Shrt, F1Long, F2Shrt, F2Long, M Long** (ou pelo CHIRP).

| Ação | O que faz |
|---|---|
| **NONE** | Nada |
| **FLASH LIGHT** | Liga/desliga a lanterna |
| **POWER** | Avança a potência (LOW1 → HIGH) e salva no canal |
| **MONITOR** | Abre/fecha o squelch. Abrir um app pelo F+7 desliga o MONITOR |
| **SCAN** | Inicia o scan · durante o scan de memória, troca de lista |
| **VOX** | Liga/desliga o VOX. Com o HOP ativo dá bipe duplo, mudo com `Beep` OFF, e não muda nada |
| **FM RADIO** | Abre o rádio FM (igual a F+0) |
| **LOCK KEYPAD** | Bloqueia/desbloqueia o teclado |
| **VFO A VFO B** | Alterna VFO A / B |
| **VFO MEM** | Alterna VFO / MR |
| **MODE** | Avança a modulação FM → AM → USB |
| **RX MODE** | Percorre os 6 modos de RxMode |
| **MAIN ONLY** | Liga/desliga "só principal" (guarda e restaura Dual Watch/Cross Band) |
| **PTT MODE** | Alterna CLASSIC/ONEPUSH na sessão (não transmite e não salva) |
| **WIDE NARROW** | Alterna a banda do VFO atual, temporariamente. Num canal HOP (sempre WIDE) dá bipe duplo, mudo com `Beep` OFF, e não muda nada |
| **MUTE** | Silencia/libera o áudio de RX |
| **RxA** | Avança o perfil de áudio de RX |
| **MESSENGER** | Abre o Messenger (de novo, na tela inicial do Messenger, volta ao rádio) |
| **HEARD** | Abre o HEARD (de novo, volta ao rádio) |
| **CALLTX** | Transmite a melodia de chamada (igual a F+9) |
| **SCRAMBLE** | Liga/desliga o scrambler do canal atual (só em FM; em AM/USB dá bipe duplo, mudo com `Beep` OFF). Ao religar, restaura o último tipo usado; após ligar o rádio, o tipo padrão é **HOP** |
| **COMPANDER RX** | Liga/desliga o compander de RX (expansor) do canal atual **sem gravar**: o `Compnd` gravado não muda (o menu mostra o valor em uso) e volta ao trocar de canal/banda, mexer no `Compnd` ou desligar o rádio. O TX não muda. Funciona em FM, inclusive nos canais prioritários C/D selecionados com **F+2** no Full Watch. Em AM/USB dá bipe duplo. Sem ícone na tela; o efeito aparece em `SetRxG = ON (COMPND)` |

---

## 8. Scan (varredura)

### 8.1 Iniciar e parar

- **Iniciar**: segure **\*** ou use uma tecla lateral com a ação **SCAN**.
- **Faixa entre VFOs**: em VFO, segure **5** para ligar a faixa de scan entre as frequências do VFO A e do B. O scan passa a varrer só essa faixa. **EXIT segurado** apaga a faixa.

| Tecla | Resultado |
|---|---|
| **MENU** curto ou **PTT**; **\*** segurado no scan de frequência | Para e fica no último sinal encontrado ou, se não achou nenhum, no ponto de partida. Com uma mensagem do Messenger chegando, fica no canal dela |
| **EXIT** curto | Para e volta ao ponto de partida |
| Abrir o **Messenger**, o **HEARD** ou um app do **F+7** | Para. Com um sinal ou uma mensagem no ar, fica ali mesmo e não corta a recepção. Sem sinal, faz como **MENU**: fica no último sinal encontrado ou, se não achou nenhum, no ponto de partida |
| **EXIT** segurado | Para e apaga a faixa de scan |
| **F+1**, **F+3** ou **VFO MEM** no scan de memórias | Para e leva ao VFO o canal encontrado, ou o de partida se nenhum foi encontrado |
| As mesmas teclas no scan de frequência; **F+2**, segurar **9**, **VFO A VFO B**, **RX MODE** e **MAIN ONLY** em qualquer scan | Para como **EXIT** e depois faz a função da tecla |

Em **CROSS BAND**, a varredura escuta o VFO que está sendo varrido. Quando ela volta ao ponto de partida, o rádio volta a receber no outro VFO. Se ela fica num sinal, o rádio continua nele até você transmitir, trocar de canal ou frequência, usar o MONITOR, fechar o HEARD ou mudar o passo, a modulação ou o Reverse.

No scan de frequência, **F+3** volta ao ponto de partida antes de ir para as memórias. Para ir ao canal gravado com a frequência do sinal que você está ouvindo, aperte **MENU** e depois **F+3**.

### 8.2 Durante o scan

- **UP/DOWN**: muda a direção e pula para o próximo.
- **Trocar a lista**: digite dois números (`00` = todas, `01`–`24`), use **F+UP/DOWN** ou segure **\*** para ir à próxima. A barra de status mostra a lista ativa. Com uma mensagem do Messenger chegando, o **\*** é ignorado até ela e o ACK terminarem; os outros dois saem do canal e podem perder a mensagem.
- **Mudar um ajuste** (potência, passo, Reverse, modulação ou scrambler): o scan continua de onde está. No scan de frequência, o ajuste fica gravado no VFO com a frequência de partida, não com a do momento.
- **Excluir**: com o scan parado num sinal, **segure MENU**. O canal/frequência sai da varredura e o scan continua. Exclusões valem até desligar o rádio. Só funciona no scan de memórias e na faixa entre VFOs; no scan comum de VFO a tecla segurada não faz nada.

### 8.3 Indicadores

- **Sparkline de RSSI**: gráfico dos últimos passos na linha do VFO.
- **Prioridade (`ScPri`, `+` no status)**: o scan confere PriCh1/PriCh2 entre os canais da lista, mas a tela e o sparkline mostram só os canais da lista, como com `ScPri` OFF. PriCh1/PriCh2 aparecem quando o rádio recebe um sinal ou uma mensagem num deles.

### 8.4 Listas de canais

- Em MR, **segure 5** para avançar a lista de scan do canal atual (ou tirar a exclusão).
- `ChList` no menu faz o mesmo. `ScList` define a lista padrão.

---

## 9. Messenger

Mensagens curtas de texto entre rádios KLEANFW (e GOGUFW, para texto em claro), por FSK. Funciona em segundo plano: você recebe mensagens em qualquer tela.

### 9.1 Abrir

- **F + MENU**, ou a ação **MESSENGER** numa tecla lateral (que também fecha).

### 9.2 Telas e teclas

| Tela | UP/DOWN | MENU | F | EXIT |
|---|---|---|---|---|
| **Início** (INBOX / COMPOSE / SENT / DRAFTS) | Move | Abre | — | Volta ao rádio |
| **INBOX / SENT** | Move | Lê | Apaga | Volta |
| **DRAFTS** | Move | Edita | — | Volta |
| **Leitura** | Mensagem anterior/próxima | INBOX: responde (`RE: `) · SENT: reenvia | Apaga | Volta à lista |
| **COMPOSE** | Move o cursor | **Envia** (num rascunho: salva e envia) | Apaga caractere | Volta sem enviar |

- O rodapé mostra `TO:` com o nome do canal ou a frequência de TX: é para onde a mensagem vai.
- Pelo código, o **PTT não transmite voz** nas telas do Messenger. Saia para a tela principal para falar.

### 9.3 Limites

| Item | Limite |
|---|---|
| Texto | 36 caracteres (vazio vira `EMPTY`) |
| Inbox | 16 mensagens |
| Sent | 8 mensagens |
| Drafts | 8 rascunhos editáveis |
| Indicativos mostrados por ACK | 3 |

Rascunhos de fábrica: `OK`, `NEED HELP`, `WHERE ARE YOU?`, `ON THE WAY`, `ARRIVED SAFE`, `CALL ME`, `NEGATIVE`, `BATTERY LOW`.

> [!WARNING]
> **Inbox, Sent e HEARD ficam só na RAM.** Elas se perdem ao desligar, reiniciar, trocar de slot do multiboot ou mudar o `SetCfg`. Rascunhos e configurações ficam salvos.

### 9.4 Como o envio funciona

1. O rádio verifica se o TX é permitido (seção 9.6).
2. Envia um quadro **WAKE** invisível e aguarda 120 ms, para acordar rádios em economia de bateria ou Dual Watch.
3. Envia a mensagem (cerca de 1,2 s no ar) e grava em **Sent**.
4. **Com `MsgAck = ON`**: espera ACK por 6 s. Sem resposta, faz **1 retentativa** e espera mais 6 s. Se o canal estiver ocupado, a retentativa é adiada em passos de 0,5 s.
5. No primeiro ACK, toca um bipe curto e continua ouvindo por mais 2,5 s para coletar até 3 indicativos.

O FSK sempre sai em **Narrow** (ou N+, com `SetNFM = NARROWER`), mesmo num canal Wide.

**Marcadores em SENT:**

| Marcador | Significado |
|---|---|
| `+` | Entregue (ACK recebido) |
| `x` | Falhou (sem ACK após a retentativa) |
| `?` | Pendente ou sem pedido de ACK |

A tela de leitura mostra `ACK: ID1 ID2 ID3` com quem confirmou.

> [!TIP]
> Para ter confirmação de entrega, deixe **MsgAck = ON nos dois rádios**: quem envia espera o ACK, e quem recebe só responde se o seu próprio MsgAck estiver ligado.

### 9.5 Como a recepção funciona

- Requer **MsgRx = ON** e **VOX = OFF** (com o HOP ativo o rádio ajusta os dois sozinho).
- O áudio fica abafado durante o quadro FSK.
- **Com o scan ligado**, o rádio para no canal da mensagem. Quando ele a reconhece, o áudio fica abafado; daí em diante **MENU**, **PTT** e abrir o Messenger ou o HEARD não a cortam (seção 8). **EXIT**, **UP** e **DOWN** saem do canal. Com `MsgRx` em ON, as teclas não bipam enquanto o scan está parado num sinal, porque o bipe desliga o receptor por uns 0,2 s.
- Mensagens duplicadas (mesmo remetente e ID) não entram de novo no Inbox, mas o ACK é reenviado.
- O ACK sai com atraso aleatório de 0,8 a 3 s, para evitar colisão entre vários rádios.
- **Alertas** (controlados por `MsgBep`):
  - nova mensagem: quatro notas de 932 Hz em dois pares, estilo "Nokia";
  - ACK: bipe curto de confirmação.
- **LED** (`MsgLed`): pisca em dupla a cada 3 s enquanto houver mensagem não lida.
- **Envelope** na barra de status enquanto houver mensagem não lida.
- Enquanto um app overlay está aberto, ACK, retentativa, alertas e LED do Messenger podem ficar pausados (comportamento observado no código, ainda não testado no rádio).

### 9.6 TX BLOCKED

Antes de cada mensagem, retentativa, ACK, PING ou PONG, o rádio verifica as condições abaixo. Se alguma falhar, aparece o aviso **TX BLOCKED** com o motivo:

| Motivo exibido | Causa | Como resolver |
|---|---|---|
| `NO FSK SELECTED` | O canal tem a política **No FSK TX** | Use outro canal ou mude a política no CHIRP |
| `TX FREQ BLOCKED` | Frequência fora do F Lock ou da faixa de RX, ou canal com `TXLock = ON` | Use uma frequência permitida (seção 21) ou ponha `TXLock` em OFF |
| `FM MODE REQUIRED` | Modulação AM ou USB | Mude `Mode` para FM |
| `CONFIG IN PROGRESS` | O CHIRP está conectado/programando | Aguarde terminar |
| `BATTERY BLOCK` | Bateria fraca (ou tensão excessiva) | Carregue a bateria |
| `FSK NOT ALLOWED` | Outros casos | — |

> [!NOTE]
> O F Lock e o TXLock valem para o Messenger como para a voz: `TXLock = OFF` não libera nada fora do plano F Lock.

### 9.7 Com Dual Watch / Full Watch

- O envio usa o canal exibido (A, B, C ou D).
- ACK e PONG saem **exatamente no canal que recebeu**, inclusive canais prioritários C/D.
- Durante a troca de mensagens, a alternância do Dual/Full Watch e a economia de bateria ficam suspensas; a barra mostra `HOLD`.

---

## 10. HEARD, Range Check e AUTO CHECK

### 10.1 HEARD

Lista as últimas 6 estações ouvidas pelo Messenger. Cada linha mostra:

- indicativo e tensão da bateria (quando disponível);
- barra e valor numérico de RSSI;
- tipo do pacote: `MSG`, `ACK`, `PNG` (PING) ou `PON` (PONG);
- idade.

**Abrir**: atribua a ação **HEARD** a uma tecla lateral ou ao `M Long` (a ação também fecha).

| Tecla | Função |
|---|---|
| **UP/DOWN** | Rola a lista |
| **MENU** | Abre o menu: **SEND PING** / **AUTO CHECK** |
| **EXIT** | Volta ao rádio |

### 10.2 Range Check (SEND PING)

1. No HEARD, **MENU → SEND PING**.
2. O rádio envia o PING e escuta por **12 s**.
3. Cada estação com `RngRsp = ON` responde com um PONG em um momento aleatório entre 3 e 9 s, levando a tensão da própria bateria.
4. As estações que responderam sobem para o topo da lista com tensão e RSSI.

### 10.3 AUTO CHECK

- No HEARD, **MENU → AUTO CHECK**: escolha **OFF, 30 s, 1 min, 5 min ou 10 min**.
- O primeiro PING sai na hora. Depois repete no intervalo escolhido, em qualquer tela normal do firmware.
- Fica adiado enquanto há voz em TX/RX, scan ou busca FM.
- **Resultado na barra de status** (no lugar do ícone de VOX):
  - elo **fixo**: recebeu PONG;
  - elo **piscando**: ninguém respondeu nos 12 s, e toca um tom descendente discreto (450 → 320 Hz).
- Um PONG recebido atualiza o HEARD sem bipe.
- Com VOX ligado, o ícone do VOX tem prioridade e esconde o do AUTO CHECK.

---

## 11. Criptografia: CryKey

### 11.1 Definir a frase-senha

1. Abra **MENU → Msg → CryKey** e pressione **MENU**.
2. Na tela **CRYKEY**, digite a frase-senha (até **10 caracteres**, maiúsculas e minúsculas são diferentes) com o editor da seção 23.
3. **MENU** salva. **EXIT** sai sem salvar. Apagar todo o texto e salvar volta à chave padrão.

Também dá para editar a CryKey pelo CHIRP (seção 25).

> [!TIP]
> Quem gravar uma mensagem cifrada ou um câmbio em HOP pode tentar adivinhar a frase num computador. Use os 10 caracteres, misture maiúsculas, minúsculas e números, e evite palavras, nomes e datas.

A chave vale assim que é salva. Ela fica no setor do Messenger, junto do `CllSgn`: no multiboot, cada banco de configuração (seção 20.1) tem a sua. Só grava na Flash quando o texto muda.

> [!IMPORTANT]
> O `Crypto.app` não é mais usado. Ao atualizar de uma versão que usava o app, digite a CryKey de novo no menu.

### 11.2 O que é cifrado

Com uma CryKey definida, **todo** texto do Messenger sai cifrado (XTEA-CTR, salt aleatório por envio).

| Cifrado | Em claro |
|---|---|
| Conteúdo da mensagem (36 bytes) | Indicativo do remetente, ID, flags |
| | Tamanho do texto |
| | ACK, PING, PONG (com tensão da bateria) e WAKE |

- Não há autenticação (MAC): a integridade depende do CRC e de uma verificação de chave de 16 bits.
- Inbox e Sent locais guardam o texto em claro.

### 11.3 Comportamento entre rádios

| Situação | Resultado |
|---|---|
| Mesma CryKey nos dois rádios | Mensagem chega normalmente |
| CryKey diferente ou ausente no receptor | Descartada em silêncio (sem Inbox e sem ACK); o remetente vê `x` |
| Receptor com firmware antigo | Rejeita o pacote cifrado |
| Rádio com CryKey recebendo texto em claro | Recebe normalmente |
| Frase vazia | Chave padrão comum a todos: o HOP funciona entre todos (`Scramb` mostra `NO KEY`) e o texto vai **em claro** |

---

## 12. Scrambler de voz (fixo e HOP)

### 12.1 Ativar

- **Menu**: `Channels → Scramb` (por canal).
- **Tecla lateral**: ação **SCRAMBLE** (liga/desliga e lembra o último tipo; padrão HOP).
- **CHIRP**: coluna `Scrambler`.
- Quando ligado, aparece um ícone de **onda dupla** na linha do VFO. Com HOP, ele fica invertido enquanto o rádio está sincronizado (seção 12.3).

> [!IMPORTANT]
> O scrambler (fixo e HOP) só funciona em **FM**, no TX e no RX. Num canal AM/USB o ajuste fica guardado, mas não inverte o áudio, o ícone não aparece, a prévia do menu não toca e o atalho **SCRAMBLE** dá bipe duplo (mudo com `Beep` OFF) sem mudar nada.

### 12.2 Scrambler fixo (2600–3500 Hz)

Inversão de espectro com portadora fixa. Os dois rádios precisam usar a mesma frequência. Ao navegar pelas opções no menu, a portadora já é aplicada como prévia.

### 12.3 HOP

O HOP troca a portadora de inversão a cada **500 ms**, numa sequência derivada da CryKey.

> [!IMPORTANT]
> **HOP não é criptografia.** Ele só impede a decodificação rápida com um scrambler de portadora fixa.

**Como funciona:**

- Enquanto o HOP está ativo, o canal opera sempre em **WIDE** (25 kHz) no TX e no RX, seja qual for o `W/N` do canal ou o `SetNFM`. Assim os dois lados sempre usam o mesmo filtro. Na tela aparece `W` (ou `WIDE`, com `SetGUI` TINY). O `W/N` gravado não muda e volta a valer quando o HOP é desligado. A ação **WIDE NARROW** não muda nada num canal HOP. As mensagens do Messenger, o burst e o toque do CALLTX saem com desvio estreito.
- O burst é lido pelo receptor do Messenger, que `MsgRx = OFF` ou `VOX` ligado desligam. Por isso, enquanto o HOP está ativo, o rádio põe **`MsgRx = ON`** e **`VOX = OFF`** e grava os dois, assim que estiver parado (fora de RX e TX). O HOP está ativo quando o canal em escuta ou o de TX está em HOP (com Dual/Full Watch, também o VFO A ou B), fora de scan. Nesse tempo o menu (`MsgRx`, `VOX`) e a ação **VOX** dão bipe duplo (mudo com `Beep` OFF). Ao sair do HOP os dois continuam assim; mude de novo se quiser.
- A cada PTT, o rádio envia a semente num curto **burst FSK** (cerca de 0,25 s) e o repete 0,5 s depois, porque o receptor FSK do UV-K1 às vezes perde um quadro isolado. Quem perdeu o primeiro sincroniza no segundo. O microfone fica mudo durante os dois bursts e só se abre por cerca de 0,2 s entre eles: **só fale quando o LED vermelho acender**, cerca de 0,8 s depois de apertar o PTT. O rádio já está transmitindo antes disso.
- A portadora salta entre **8 valores de 2600 a 3500 Hz** (128,6 Hz entre eles), a faixa inteira que o chip permite.
- A ordem é escolhida para ficar longe de um scrambler fixo: cada valor sai uma vez a cada 4 s, e a portadora seguinte fica a pelo menos 386 Hz da anterior (257 Hz dois slots depois), exceto na troca de bloco, que cai num resync silenciado. Um rádio com scrambler fixo, em qualquer valor, passa a pegar em geral só trechos curtos e soltos de fala, em vez dos longos trechos quase claros de antes.
- Aos **8 s** de TX e depois a cada **16 s** (24 s, 40 s…), um novo burst ressincroniza os receptores. O microfone fica mudo cerca de 0,3 s em cada um, com o LED vermelho apagado, e o receptor fica em silêncio nesse instante (em vez de tocar o tom de dados).
- No RX, um leve "tique" a cada 0,5 s é normal (o áudio é silenciado ±8 ms em cada troca).
- O receptor tolera desvanecimentos: a sessão só termina 2 s após o último sinal. Quando o câmbio acaba de fato, ela termina 0,5 s depois. Uma resposta sem scrambler que comece depois disso é ouvida em claro; a que começar antes sai embaralhada até o fim. Quem mostra o fim é o aviso do `STE`, um tom subaudível de 0,2 s que todo câmbio HOP manda, com `STE` ON ou OFF.
- **Com Dual ou Full Watch**, depois de receber um burst o rádio fica no canal HOP até a sessão terminar, e só então volta a escutar os outros canais. Assim ele entende a voz que só abre o squelch depois dos bursts e a que volta depois de sumir por menos de 2 s. Se o sinal for fraco demais para abrir o squelch, a espera acaba 2 s depois do último burst recebido.
- **Sincronismo na tela**: o ícone de onda dupla fica **invertido** enquanto a sessão HOP está ativa naquele VFO. No RX isso significa que o burst foi recebido e conferido; no TX, que foi enviado. Com o ícone normal num câmbio HOP, o receptor não sincronizou: confira os requisitos abaixo e espere o próximo resync (até 16 s).
- Em câmbios longos, a partir do primeiro resync (8 s) o receptor mede a diferença de relógio para o transmissor e passa a acompanhá-la entre os resyncs.
- Num canal HOP o receptor não entra em economia de bateria (BatSav), para não perder o burst.

**Requisitos no receptor:**

- canal de RX também em **Scramb = HOP** (o rádio então põe `MsgRx = ON` e `VOX = OFF` sozinho);
- mesma CryKey (ou nenhuma nos dois);
- **mesma versão do HOP**: rádios com firmware anterior a esta mudança usam outra sequência e não decodificam (o burst é recusado como CryKey diferente);
- não estar em scan.

**Se um burst não chegar bem ao receptor:**

- **O primeiro do câmbio**: o receptor sincroniza na repetição, 0,5 s depois.
- **Os dois primeiros**, ou se você entrou no meio do câmbio: o áudio sai embaralhado, ou mudo se o burst chegou com erros, até o próximo ressincronismo, em até 16 s.
- **Um ressincronismo**: a voz continua, com o relógio que o receptor já tinha.
- **Com um único bit errado nos dados**: o burst é corrigido e aproveitado. Já a sincronização, que vem antes dos dados, tem de chegar sem nenhum erro: senão o burst se perde.

**Se o fim do câmbio não chegar ao receptor:**

- A sessão dura até 2 s depois do último sinal, e uma resposta sem scrambler que comece antes disso sai embaralhada até o fim. Acontece se o sinal sumir antes do fim, se quem falou usa a versão 0.5.3 ou anterior com `STE` OFF, ou numa repetidora: em geral ela não repassa o aviso do `STE`, e os 2 s só contam depois que a portadora dela cai.
- Para ouvir essa resposta, com o canal HOP como principal, segure SIDE1 **duas vezes** (ação **SCRAMBLE**, a de fábrica): a primeira desliga o scrambler, e a segunda o liga de novo, pronto para o próximo câmbio HOP. Se você parar na primeira, a sua voz sai em claro.
- O contrário é raro: o receptor toma um som por esse aviso e, logo depois, o sinal some por 0,5 a 2 s. A sessão termina antes da hora, e a voz volta no próximo ressincronismo, em até 16 s.

Com **CryKey diferente**, o burst chega e é recusado: o câmbio fica **mudo** (muito raramente, embaralhado).

**Sem CryKey**, o HOP usa uma chave padrão, que é pública: qualquer KLEANFW sem CryKey entende a voz. O menu avisa: `Scramb` mostra `NO KEY` abaixo de `HOP`.

**Outros detalhes:**

- O burst sai mesmo em canais com No FSK TX.
- Um TX HOP sem sessão usa uma portadora fixa derivada da chave, então nunca sai em claro.
- O CALLTX sempre sai **sem** scrambler e em Narrow (seção 14).

---

## 13. Largura de banda: W, N e N+

| Modo | Canal | Filtro de RX | Filtro de RX (sinal fraco) | Áudio TX |
|---|---|---|---|---|
| **Wide (W)** | 25 kHz | 7,0 kHz | 4,0 kHz | 3,0 kHz |
| **Narrow (N)** | 12,5 kHz | 4,0 kHz | 2,0 kHz | 2,5 kHz |
| **Narrower (N+)** | 6,25 kHz | 3,0 kHz | 2,0 kHz | 2,5 kHz |
| **AM em N** | 8,33 kHz | 3,5 kHz | 3,0 kHz | sem TX |
| **USB em W** | SSB | 3,0 kHz | 2,0 kHz | sem TX |
| **USB em N** | SSB e CW | 2,0 kHz | 2,0 kHz | sem TX |

- **W/N** define a banda de cada canal. **SetNFM** define se "Narrow" significa N (12,5 kHz) ou N+ (6,25 kHz) em todos os canais FM.
- **AM e USB** têm filtros próprios e não seguem o `SetNFM`: a tela mostra só `W` ou `N`. Em AM, `W` é o mesmo filtro do FM (7,0 kHz).
- Na tela: `W` / `N` / `N+` (GUI CLASSIC) ou `WIDE` / `NAR` / `NAR+` (GUI TINY).
- **Padrões**: canais e VFOs novos ficam em **Wide** (mesmo padrão do firmware F4HWN). O mesmo vale para o Reset e para o Search Frequency + SAVE; o Search Tone mantém o `W/N` do canal. Canais e VFOs já gravados mantêm o `W/N` escolhido. O Reset deixa `SetNFM = NARROW`.
- N e N+ usam o mesmo filtro para sinal fraco, então **N+ não aumenta o alcance** e reduz o desvio de TX.
- **Exceção, HOP**: num canal com `Scramb = HOP` (em FM), TX e RX usam sempre Wide, e a tela mostra `W` (ou `WIDE`). O `W/N` gravado volta a valer quando o HOP é desligado (seção 12.3).
- **Exceção, CALLTX**: a melodia de chamada sai sempre em Narrow (ou N+, com `SetNFM = NARROWER`), mesmo num canal Wide ou HOP (seção 14).

---

## 14. CALLTX (melodia de chamada)

- **F + 9** (ou a ação **CALLTX**) transmite a melodia de chamada uma vez (cerca de 1,7 s).
- Não funciona durante RX, TX ou scan (bipe duplo, mudo com `Beep` OFF).
- Sai sem Roger/MDC e sem scrambler.
- Sai sempre em **Narrow** (ou N+, com `SetNFM = NARROWER`), mesmo num canal Wide ou HOP, para não fechar o squelch de quem recebe. Um rádio em Wide ouve o toque mais baixo.
- **Melodia**: dois grupos de 8 notas rápidas, alternando 1568 e 1976 Hz, com uma pausa curta entre eles.
- **Configuração** (Audio): `CllVol` escolhe LOW ou HIGH.

> [!NOTE]
> O CALLTX é uma transmissão real: respeita F Lock e TXLock como a voz.

---

## 15. Rádio FM comercial

Requer **os dois** apps `FMVFO.app` e `FMMemory.app`. Sem eles, F+0 não abre nada e dá bipe duplo (mudo com `Beep` OFF).

### 15.1 Abrir e fechar

- **F + 0** abre o último modo usado (VFO ou Memória). Com o **MONITOR** ligado, não abre.
- **EXIT** ou **F + 0** fecham e voltam exatamente à tela e ao modo VFO/MR de onde você saiu.
- Na primeira instalação, o FM abre em **87,5–108 MHz**. Quem atualizou o firmware sem nunca ter usado o FM começa em 64–76 MHz: troque a banda com **F+1**.

### 15.2 Teclas

| Tecla | Função |
|---|---|
| **0–9** | Digita a frequência (VFO) ou o canal com 2 dígitos (Memória) |
| **UP/DOWN** | Sintonia ou canal |
| **\*** | Scan manual (UP/DOWN continua em qualquer direção) |
| **MENU** | Menu FM: Save e Live RSSI (VFO, abre no Save) ou Live RSSI/Name/Delete (Memória). Com o menu aberto só UP/DOWN, MENU e EXIT funcionam |
| **EXIT** | Apaga dígito / fecha menu / para o scan / sai |
| **F+1** ou segurar **1** | Troca a banda: 87,5–108, 76–108, 76–90 ou 64–76 MHz |
| **F+3** ou segurar **3** | Alterna FM VFO ↔ FM Memória |
| **F+\*** ou segurar **\*** | Scan automático (confirme com MENU ou \*); durante um scan, para o scan |
| **PTT** | Fecha o FM durante uma chamada (seção 15.4). Com o FM tocando, não faz nada |
| **F+0** ou segurar **0** | Sai |

### 15.3 Recursos

- 48 memórias com nome (renomear e apagar pelo menu, editor da seção 23).
- **Salvar no VFO**: MENU, MENU abre o Ch Save e um terceiro MENU grava. O Ch Save abre na memória que já tem a frequência, senão na primeira vazia, senão no CH-01. UP/DOWN ou 2 dígitos escolhem outra. Uma memória ocupada aparece como `05 - NOME` (ou `05 - 101.5` sem nome); `CH-05` é memória vazia. Salvar de novo a mesma frequência mantém o nome. Com um só dígito digitado, qualquer outra tecla apenas o apaga: o MENU sempre grava na memória que está na tela.
- O cabeçalho do VFO mostra `VFO CH05` quando a frequência sintonizada já está salva. F+3 fica no VFO se a banda não tem memórias.
- **Scan automático**: percorre a banda selecionada uma vez, do início ao fim, e troca as memórias pelas estações encontradas. UP/DOWN e F+1 não agem enquanto ele roda. Se não achar nenhuma, o FM abre no VFO.
- **LIVE RSSI**: medidor de sinal atualizado continuamente. Em OFF, o sinal é medido uma vez a cada sintonia.

### 15.4 Chamadas com o FM aberto

- Se o canal de rádio selecionado receber sinal, o FM cede a tela e o áudio. Cinco segundos após o fim da recepção, o FM volta no mesmo modo, banda e frequência.
- Isso vale também com o scan manual parado numa estação. Só enquanto um scan procura estações o rádio não interrompe.
- Em **CROSS BAND**, quem interrompe o FM é o VFO que recebe. Depois de fechar o FM, o PTT transmite no outro, como sempre.
- Num canal com **CTCSS/DCS**, só uma chamada com o tom certo interrompe o FM. Um sinal sem o tom apenas acende o LED verde (e, com `SetTmr` ON, conta o tempo de RX na barra de status), e o FM continua. Se o canal for de UHF, o FM pode enfraquecer enquanto esse sinal durar e nos 5 segundos seguintes.
- **Para responder**: aperte o **PTT** durante a chamada ou nesses cinco segundos. O primeiro aperto fecha o FM e **não transmite**; solte e aperte de novo para falar. **EXIT** também fecha.
- **Para o PTT não fechar o FM**: bloqueie o teclado com o FM aberto (segure **F**). Bloqueado, o PTT não faz nada, em qualquer opção do `SetLck`, e só o **EXIT** fecha o FM durante a chamada.
- **Com o FM aberto, o rádio não recebe mensagens** do Messenger nem responde a elas, e uma chamada em **HOP** chega embaralhada. Feche o FM para usar os dois.

---

## 16. Search Frequency e Search Tone

Requer o `Search.app`.

- **F + 4**: busca a frequência de um transmissor próximo.
- **F + \***: identifica o tom CTCSS (50 tons) ou código DCS (104 códigos) do sinal.
- Os dois partem do canal exibido (inclusive C/D no Full Watch).
- A busca sempre recebe em **FM**, mesmo com o VFO em AM ou USB: CTCSS e DCS só existem em FM.

| Tecla | Função |
|---|---|
| **\*** | Reinicia a busca |
| **MENU** (com resultado) | Abre **SAVE** |
| **EXIT** ou **PTT** | Sai |

**Salvar o resultado:**

1. **MENU / SAVE**.
2. Escolha o canal com **UP/DOWN** ou 4 dígitos. Vazios aparecem como `CH-xxxx`; ocupados mostram número e nome.
3. **MENU** e confirme `SAVE?` com **MENU** de novo. O canal abre direto em MR.

Canais criados pela busca de frequência mantêm a potência que estava em uso, ficam em **WIDE** e, na banda aérea, em **AM** (a busca de tom mantém o `W/N` do canal).

---

## 17. Spectrum

**F + 5** abre o analisador em MR ou VFO. Se o scan comum estiver em andamento, o rádio encerra o scan e volta ao canal ou à frequência de partida antes de abrir o Spectrum. Uma faixa A–B já definida continua ativa.

- **Em MR**: varre a lista de scan do canal que estava na tela (**ChList**) e mostra nome, frequência, modulação e banda de escuta do canal selecionado. Depois da tecla 6, a banda mostrada é a escolhida. A **ScList** do scan de memória não é usada nem alterada.
  - Canal com `ChList` **01–24**: varre os canais dessa lista. Canais excluídos (MENU segurado) ficam de fora, como no scan de memória. Com a prioridade ligada (`+`), os 2 canais prioritários entram na varredura da lista deles (o Spectrum não vigia a prioridade).
  - Canal com `ChList` **ALL**: varre os canais que estão em alguma lista. Canais com `ChList OFF` e canais excluídos ficam de fora.
  - Canal com `ChList` **OFF**: varre todos os canais gravados, com ou sem lista, inclusive os excluídos e os prioritários.
  - Se a lista não tiver nenhum canal para varrer (por exemplo, o único canal dela está excluído), o Spectrum passa para `ALL` e, se `ALL` também estiver vazia, para todos os canais (`OFF`).
  - No canto superior esquerdo aparecem a lista e o número de canais varridos, por exemplo `RPT 12`, `03 7`, `ALL 42` ou `OFF 60`.
  - Embaixo, `M:1` e `M:<n>` são a primeira e a última posição dentro da lista, não o número do canal. Uma lista com os canais 150–154 mostra `M:1` e `M:5`.
  - A varredura mede todos os canais com o receptor em FM, seja qual for a modulação do canal em que o Spectrum foi aberto. A modulação de cada canal entra quando a escuta dele abre.
- **Em VFO**, o gráfico mostra uma janela de 16 a 2.048 pontos. O deslocamento inicial com **UP/DOWN** corresponde ao passo de varredura multiplicado pela metade do número de pontos. Com 64 pontos e passo de 25 kHz, cada toque desloca a janela em 800 kHz. Na grade de **8,33 kHz**, o rádio arredonda o deslocamento para o múltiplo de 25 kHz mais próximo.
  - Com o passo de **8,33 kHz**, três intervalos completam exatamente 25 kHz. A varredura parte da borda esquerda, sem arredondar cada frequência para outro canal.
  - A borda direita indica a última frequência da grade. Com `350 En` desligado e passo de 25 kHz, a janela logo abaixo de 350 MHz inclui 349,975 MHz.
  - Durante a escuta, a barra de status mostra o nome do canal MR que tem exatamente a frequência do pico. Varrendo, ou sem canal nessa frequência, a barra fica sem nome.
- **Nos dois modos**: a frequência, a modulação e a banda de escuta do pico ficam na linha de cima do gráfico, com a mesma fonte. Durante a escuta, a modulação e a banda mostradas são as que estão em uso.
  - Em MR, a seta embaixo marca o canal mostrado e fica nele até a varredura achar outro pico.
  - Em VFO, a seta marca o passo do pico atual e volta para a borda esquerda enquanto não há pico. A frequência mostrada continua a do último pico.

**Na faixa A–B**, o Spectrum usa os limites definidos e mostra o passo em uso e o número de pontos de recepção. A contagem inclui o limite superior quando o passo chega exatamente até ele. Se a faixa exigir mais de 65.535 posições, o rádio aumenta o passo temporariamente até a menor opção que caiba. Ao sair, a preferência anterior continua salva, a menos que você mude o passo. As teclas **1 / 7** percorrem os passos compatíveis. A faixa fica fixa e as teclas **4**, **5** e **MENU** curto ficam inativas no gráfico.

Com `350 En` desligado, a varredura pula as frequências de 350 até antes de 400 MHz; na faixa A–B, esse trecho fica vazio no gráfico. Ao digitar dentro dele, o rádio escolhe a borda válida mais próxima, e **UP/DOWN** atravessa o trecho no sentido do ajuste (abaixo de 350 MHz, a janela em VFO encosta alinhada ao passo, sem desvio de 10 Hz).

**Quando a escuta abre (VFO, MR e faixa A–B):**

- **Nível:** o rádio estima o ruído na primeira passagem, pela média das leituras sem a maior delas. O disparo começa **8 dB acima do ruído** e a linha que abre a escuta fica **2 dB acima do disparo**. Ajuste o disparo com **\* / F**.
- **Lista ou faixa com mais de uma banda:** o rádio estima o ruído de cada banda e parte da mais ruidosa, para não abrir no ruído dela. Por isso, com VHF e UHF juntos, a linha pode ficar mais alta que numa lista de uma banda só. O disparo nunca começa mais de 20 dB acima da média geral. Se o único canal de uma banda já estiver transmitindo com sinal fraco quando o Spectrum abre, o rádio toma esse sinal por ruído e a linha sobe, no máximo até esse limite. Baixe o disparo com **F** ou, com o canal em silêncio, segure **MENU** para recalibrar.
- **Confirmação:** ao fim de cada passagem, o rádio volta ao pico mais forte que atingiu a linha e confirma o sinal antes de abrir o áudio e acender o LED verde. Se ele sumiu, o rádio verifica o segundo pico, desde que também tenha atingido a linha.
- **Passagens:** até 128 canais ou pontos, cada sentido da varredura conta como uma passagem. Acima disso, o rádio os percorre em fases intercaladas e avalia os picos ao fim de cada fase. Em MR, a primeira recepção espera todas as fases, para medir todas as bandas da lista.
- **Chamadas breves:** uma transmissão curta pode terminar antes da próxima visita à frequência. Em VFO, prefira **64 ou 128 pontos** se cobrirem a faixa desejada.
- **Portadora constante:** um sinal que nunca some, como um espúrio, segura o áudio se passar da linha. Ignore-o com **SIDE1** ou suba o disparo com **\***.

Quando uma transmissão cai abaixo da linha pontilhada (ou da marca no medidor, na escuta fixa), o Spectrum aplica uma **tolerância adaptativa automática** antes de cortar o áudio e retomar a varredura:

- **Queda forte (4 dB ou mais abaixo da linha):** fecha após 2 leituras consecutivas (cerca de 32–64 ms nominais).
- **Queda leve (menos de 4 dB abaixo da linha):** fecha quando 4 das últimas 5 leituras ficam abaixo da linha (cerca de 96–128 ms nominais), exigindo que a leitura mais recente esteja abaixo da linha.
- **Oscilações breves e recuperação:** mantêm a recepção, e um pico isolado durante o ruído não reinicia toda a tolerância.
- **Cauda CSS e monitor:** o fim de transmissão por CSS continua fechando o áudio normalmente; na escuta fixa, o **MONITOR** (`SIDE1`) mantém o áudio aberto.
- **Tique no áudio:** para conferir se a estação continua no ar, o rádio às vezes troca o filtro de escuta pelo da varredura e volta, com o áudio aberto. Essa troca pode soar como um tique leve. Com o sinal estável, ela ocorre cerca de uma vez a cada meio minuto. É mais frequente no começo de cada transmissão e com a estação em movimento, principalmente se o sinal for fraco.
- **Outro sinal por perto:** se outro sinal continuar dentro do filtro de escuta quando a estação termina, ele pode segurar o áudio aberto. O rádio confere de novo em até cerca de meio minuto e fecha se o filtro da varredura já ler abaixo da linha. Para retomar a varredura antes, aperte **UP** ou **DOWN**.
- **Escuta em 12,5k ou 6,25k com passo de 15 kHz ou mais (MR e faixa A–B):** o filtro da varredura é mais largo que o de escuta e também ouve o outro sinal, por isso o rádio não repete a conferência. A troca praticamente só ocorre quando o sinal cai abaixo da linha, mas outro sinal dentro do filtro pode segurar o áudio sem limite de tempo. Em MR, vale o último passo escolhido em VFO ou na faixa A–B (25 kHz de fábrica).

Quando o áudio fecha, se outro canal ou passo estiver transmitindo, ele é sintonizado logo em seguida. Uma transmissão em andamento não é interrompida por outra mais forte.

A linha pontilhada do gráfico e a marca no medidor indicam o nível que abre a escuta e serve de referência para o fechamento adaptativo. Em `M<atual>/<disparo>`, o disparo fica 2 dB abaixo da linha. Cada medição usa a correção de dBm da sua faixa e a escala cobre pelo menos 10 dB. Cada coluna mantém seu pico visual por um tempo próprio. Só uma medição da passagem atual pode abrir o áudio.

Se a tecla **9** descer o topo da escala abaixo do nível de disparo, a linha e a marca somem, porque esse nível ficou fora da escala. A escuta continua abrindo no mesmo nível, e o valor continua em `M<atual>/<disparo>`. A tecla **3** traz a linha e a marca de volta, com o mesmo disparo.

O Spectrum escuta sempre **sem scrambler**, mesmo que o canal ou VFO de onde ele foi aberto tenha um. O scrambler do canal volta ao sair.

### 17.1 Teclas no gráfico

| Tecla | Função |
|---|---|
| **1 / 7** | Passo de varredura + / −. O centro da vista fica ancorado em todas as trocas de passo, quantidade de pontos (**4**) ou reset (segurar **MENU**), mesmo que uma combinação larga (como `1024x`/`2048x` em `100k`) encoste temporariamente no limite da faixa; apenas **UP/DOWN** (ou nova frequência) desloca esse centro (abaixo de 2,5 kHz o rótulo inferior mostra o centro; de 2,5 kHz para cima, as bordas) |
| **2 / 8** | Aumenta ou diminui o deslocamento de **UP/DOWN** em quatro passos de varredura (25 kHz na grade de 8,33 kHz). A tecla **8** desfaz o aumento feito com **2** e mantém o deslocamento acima de zero |
| **3 / 9** | Topo da escala +5 / −5 dB. Muda só o gráfico: a escuta continua abrindo no mesmo nível |
| **\* / F** | Nível de disparo sobe / desce 1 dB. Com a linha pontilhada fora do gráfico, cada toque também sobe o topo da escala 5 dB, até ela reaparecer |
| **4** | VFO: número de pontos 16 / 32 / 64 / 128 / 256 / 512 / 1024 / 2048 e volta para 16 · MR: `ALL`, depois cada lista com canais (`01`, `02`…), depois `OFF` (todos os canais) e volta para `ALL`. Vale só no Spectrum: não muda a **ScList** nem a lista do canal. A cada troca, a escala e o nível de disparo são recalibrados na primeira varredura da nova lista, como ao abrir o Spectrum |
| **5** | Digitar uma frequência como na tela VFO, no próprio campo de frequência do topo central (o gráfico continua atrás, parado enquanto digita): os dígitos preenchem `---.---` (MHz.kHz, ponto fixo; um dígito a mais de MHz, `----.---`, se a frequência exibida no topo central estiver acima de 1 GHz; aí, como no VFO, o 1º dígito `0` fica abaixo de 1 GHz, `0125300` = 125.300, e `2` a `9` passam para 6 dígitos, `462300` = 462.300) e a frequência vale ao digitar o último. MENU aplica antes, completando com zeros (`1 4 5` MENU = 145.000). EXIT apaga um dígito; sem dígitos, cancela. Segurar uma tecla não repete (uma pressão, uma ação). Fora da banda, vai para o limite da banda. No gráfico em VFO, a frequência digitada fica no centro do eixo, com qualquer passo (perto do limite da banda, a faixa para na borda da banda). Se estiver escutando, o áudio fecha, e EXIT sem digitar recomeça a varredura. Em VFO, a escala e o nível de disparo são recalibrados na primeira varredura da nova frequência, como ao abrir o Spectrum |
| **0** | Muda a modulação (só em VFO) |
| **6** | Largura de banda de escuta 25k / 12,5k / 6,25k, aplicada na hora. Em MR vale para todos os canais, no gráfico e na escuta, até sair, segurar MENU ou voltar para MR vindo do VFO (MENU curto); antes dela, cada canal usa a própria banda. O canal não muda |
| **UP/DOWN** | Desloca a faixa / retoma a varredura. Em MR, escutando um canal: pula esse canal e sintoniza o próximo com sinal no sentido da tecla (veja abaixo) |
| **SIDE1** | Ignora o pico atual (o canal ou passo que está tocando) até sair do Spectrum |
| **SIDE2** | Luz sempre acesa → sempre apagada → automática (como **F+8**). Vale até sair do Spectrum |
| **MENU** curto | Alterna entre VFO e MR (veja abaixo) |
| **Segurar MENU** | Volta tudo ao padrão, sem trocar de modo |
| **PTT** | Para no pico e escuta. Sem pico ainda, não faz nada: logo depois do fim de uma recepção (até a meia varredura seguinte terminar, mesmo com a frequência do último pico na tela), depois do SIDE1 ou de um reinício da varredura |
| **EXIT** | Sai. Em VFO salva o passo de varredura e o número de pontos (a flash só é gravada se um deles mudou); em MR não grava nada. O topo da escala e o nível de disparo não são salvos: eles são calibrados a cada entrada |

Em MR, as teclas 1, 7, 2, 8, 5 e 0 ficam inativas: o gráfico mostra a lista inteira, sem uma faixa para deslocar ou digitar, e cada canal é ouvido na própria modulação.

**Luz de fundo:** segue o `BLTime`. Qualquer tecla acende a luz e reinicia o tempo, e **EXIT** com a tela apagada só acende. Quando uma transmissão é encontrada, a luz acende e o tempo recomeça. O fim da transmissão não muda a luz. Com `BLTime = OFF` a luz fica no `BLMin`; com `ON` fica sempre acesa.
- **Luz fixa (SIDE2):** o 1º toque deixa a luz sempre acesa e o 2º sempre apagada, mesmo com teclas e transmissões; o 3º volta ao `BLTime`. A barra de status mostra a lâmpada do **F+8** ao lado da bateria (cheia = acesa, vazia = apagada); com ela, um nome de canal de 10 letras perde a última. Com a luz apagada fixa, **EXIT** sai direto. Ao sair do Spectrum a luz fixa é cancelada, inclusive a que vinha do **F+8**.

**Alternar entre VFO e MR (MENU curto):** a troca vale só dentro do Spectrum e não grava nada na flash. Se um canal estiver tocando, o áudio fecha. A escala e o nível de disparo são recalibrados na primeira varredura, como ao abrir o Spectrum.
- **MR → VFO:** a faixa fica centrada na frequência que estava no topo do gráfico, com a modulação e a banda de escuta mostradas.
- **VFO → MR:** varre a última lista usada no Spectrum desde que ele foi aberto. Se ele foi aberto em VFO, começa em `ALL`. Cada canal volta a usar a própria modulação e a própria banda, mesmo que a tecla **6** tenha sido usada antes.
- Sem nenhum canal gravado, ou com uma faixa de scan ativa, o MENU curto não faz nada.
- **EXIT** volta ao canal ou VFO de onde o Spectrum foi aberto. O **PTT** duas vezes leva o pico para o modo em uso.

**Pular para o próximo sinal (MR, UP/DOWN escutando):** o áudio do canal atual fecha e a busca anda pela lista a partir dele, no sentido da tecla (**UP** = canais seguintes). O primeiro canal acima da linha pontilhada é sintonizado, depois de o rádio confirmar que o sinal continua lá. Se ele sumiu, a busca segue para o próximo. Depois do último canal, a busca continua do primeiro (e, com **DOWN**, do último). O canal pulado fica de fora só durante essa busca: se nenhum outro canal tiver sinal, depois de uma volta pela lista ele é ouvido de novo, se ainda estiver transmitindo; e, quando a recepção encontrada termina, ele volta a valer como qualquer outro. Com **SIDE1** na recepção encontrada, o canal é ignorado e a busca continua, ainda sem o canal pulado. **UP/DOWN** durante a busca, antes de ela achar sinal, é ignorado. Por isso, segurar a tecla pula de sinal em sinal. Uma busca que para cedo não muda a escala do gráfico nem o gatilho automático.

**Ignorar um canal (SIDE1)** interrompe a medição do canal ou passo escolhido e a varredura continua. A coluna fica vazia quando nenhum outro ponto medido ocupa a mesma posição. A exclusão vale apenas na sessão atual e não grava nada na flash.
- Sem pico ainda, por exemplo logo depois de outra exclusão, o SIDE1 não faz nada. Espere a varredura achar o próximo sinal.
- Com mais de 128 canais ou passos, os vizinhos que compartilham a coluna continuam visíveis. Só as 15 últimas exclusões ficam valendo.
- Deslocar a janela apaga as exclusões e substitui o histórico na nova varredura sem deixar o gráfico em branco. Mudar o passo, a quantidade de pontos, a modulação do gráfico, o modo ou a lista limpa o histórico e as exclusões. Segurar MENU ou sair também apaga as exclusões.

### 17.2 Teclas na escuta

| Tecla | Função |
|---|---|
| **UP/DOWN** | Ajuste fino (ou ajuste do ganho, com o menu de ganho aberto) |
| **MENU** | Percorre os ganhos LNAs → LNA → PGA |
| **5** | Digitar uma frequência para a escuta (só em VFO), com o mesmo editor do gráfico (seção 17.1), no campo do topo central sobre o medidor S. A faixa do gráfico não muda, e o segundo PTT leva essa frequência |
| **SIDE1** | Monitor |
| **0** | Muda a modulação da escuta (só em VFO; a escuta continua abrindo com o mesmo nível de disparo) |
| **6** | Largura de banda de escuta (em MR continua valendo depois do EXIT, para todos os canais; o canal não muda) |
| **EXIT** | Fecha o menu de ganho / volta ao gráfico |
| **PTT** de novo | Leva o pico para o modo em uso no Spectrum (canal MR ou VFO ativo) e sai, **sem transmitir** |

Na escuta fixa, o ajuste fino e a troca de modulação preservam a janela do gráfico. As leituras do medidor ficam fora do histórico da varredura. Em MR, a escuta usa a modulação e a banda do canal (ou a banda escolhida com a tecla 6), inclusive quando o sinal cai e volta.

**Solte o PTT entre os dois toques.** O segundo toque só é aceito depois de soltar o primeiro. A tela principal volta quando você solta o segundo, mesmo que aperte outra tecla junto.

- **Spectrum em MR**: o rádio vai para o canal do pico, com as configurações do canal.
- **Spectrum em VFO**: o rádio vai para o VFO (ou continua nele), mesmo que a frequência esteja salva num canal MR (nada do canal é aplicado). A frequência entra como se tivesse sido digitada, mas com a largura de banda da escuta do Spectrum: 25k vira **W**, 12,5k vira **N** e 6,25k vira **N+**. Como N+ é a opção global **SetNFM**, ela é ligada ou desligada para bater com o Spectrum, o que vale para todos os canais Narrow. Modulação, passo e potência são os do VFO. Tons, offset e reverse são zerados. Na transferência, o rádio conserva a frequência exata do pico ou do ajuste fino. Por exemplo, 145,123 MHz continua em 145,123 MHz mesmo com passo de 12,5 kHz. Ao recarregar o VFO depois, o rádio volta a aplicar o arredondamento normal.
- Em **FULL RX RESPOND** e **MAIN TX FULL RX**, se **C ou D** estiver selecionado, o segundo **PTT** substitui o canal ou a frequência dessa posição na RAM. A, B e os valores de `PriCh1` e `PriCh2` ficam preservados.

A largura de banda de escuta começa igual à do VFO ou canal ativo ao apertar F+5 (W = 25k, N = 12,5k, N com SetNFM = 6,25k). O filtro é o mesmo da tela principal: em AM e USB, 25k usa o filtro de `W` dessa modulação, e 12,5k e 6,25k usam o de `N` (seção 13).

---

## 18. Dual Watch e Full Watch

Configure em **Radio → RxMode** (ou com a ação **RX MODE**):

| Modo | Comportamento |
|---|---|
| **MAIN ONLY** | Só o VFO principal |
| **DUAL RX RESPOND** | Escuta A e B; responde no que recebeu |
| **CROSS BAND** | Recebe num VFO e transmite no outro |
| **MAIN TX DUAL RX** | Escuta A e B; transmite sempre no principal |
| **FULL RX RESPOND** | Escuta A, B, PriCh1 (C) e PriCh2 (D); responde no que recebeu |
| **MAIN TX FULL RX** | Escuta A, B, C e D; transmite no principal |

- Depois de receber um burst de HOP, o rádio fica no canal até a sessão terminar, mesmo que o sinal suma por um instante (seção 12.3).
- No Full Watch, **F+2** percorre A → B → C → D (entradas inválidas ou repetidas são puladas). Depois de uma escolha manual, o alvo exibido vira o alvo do PTT.
- Em C/D, **UP/DOWN** e a digitação do número de memória mudam o canal em uso na RAM. A/B e os valores de `PriCh1` e `PriCh2` ficam preservados. Ao desligar o rádio, C/D voltam aos canais configurados.
- **F+3** num canal C/D alterna o modo VFO/MR desse canal prioritário sem mexer no A/B.
- Edições no menu valem para o canal exibido (inclusive C/D).
- Messenger, Search, Spectrum, CALLTX e PTT seguem o canal exibido.
- Em todos os modos (MAIN ONLY incluído), o VFO que está recebendo (squelch aberto, inclusive com MONITOR) ou transmitindo aparece dentro de uma caixa (contorno contínuo de 1 px, cantos arredondados) em volta do nome, com o interior invertido: texto claro sobre fundo escuro, formando um bloco escuro único. Sem nome na tela (VFO em frequência, `ChDisp` FREQ ou CHANNEL NUMBER), a caixa envolve a frequência ou o `CH-xxxx`. Abaixo de 1 GHz, ela desce no canto superior direito e fica justa nos 2 dígitos pequenos (num canal, desviando também da etiqueta da lista); a partir de 1 GHz, termina logo após o último dígito. Em `NAME + FREQ` a caixa envolve a frequência, logo abaixo do nome (em MAIN ONLY, a frequência grande abaixo do nome, com o mesmo degrau).

---

## 19. Apps overlay

O rádio guarda **até 96 apps** na Flash externa, numa área de 768 KiB dividida em páginas de 4 KiB, a mesma do F4HWN v8. Cada app ocupa só as páginas de que precisa (2 na maioria). Instale os `.app` pela página **Apps** do UV Studio com o rádio ligado normalmente.

### 19.1 Lista de apps

- **F + 7** abre a lista, na ordem definida no UV Studio (4 por tela).
- **UP/DOWN** move (segure para rolar rápido), **\*** alterna entre tamanho e versão, **MENU** abre, **EXIT** sai.
- `NO APPS` = nada instalado. `APP ERROR` = falha ao abrir (qualquer tecla fecha).

### 19.2 Apps disponíveis no código

| App | Função |
|---|---|
| **FMVFO / FMMemory** | Rádio FM (seção 15) |
| **Search** | Busca de frequência e tom (seção 16) |
| **SystemInfo** | Informações do sistema, bateria, armazenamento e pilha |
| **APRS RX** | Decodifica APRS (AX.25/AFSK 1200, Mic-E). Em um quadro com posição, **7** abre o QR Map na hora |
| **QR Map** | Mostra a posição recebida no APRS RX, no EPIRB 406 ou nos apps Sonde M10/MRZ/RS41 como QR code para abrir no mapa do celular. **UP/DOWN** ou **1–5** trocam o formato, **EXIT** volta ao app de origem. Abrir o QR (tecla **7**, sem confirmação) apaga os quadros recebidos e interrompe a recepção até voltar |
| **APRS TX** | Beacon de posição APRS |
| **APRS Edit** | Editor do perfil APRS (indicativo vazio = usa o `CllSgn`) |
| **APRS DIGI** | Digipeater WIDE1-1 / WIDE2-1 |
| **KISS TNC** | Usa o rádio como TNC para o APRSdroid via USB. Também passa frames U/S do AX.25 (modo conectado) |
| **ACARS RX** | Recebe ACARS em AM: no VFO selecionado, se ele estiver entre 129 e 137 MHz; senão, em 131,550 MHz, o canal mundial. Na Europa também se usa 131,725 MHz |
| **Beam** | Envia o canal da tela para outro rádio (seção 19.3) |
| **Beacon** | Transmissor de raposa/ARDF em CW. Abre em `READY` e só transmite depois de **MENU** |
| **FoxHunt** | Caça de raposa por intensidade de sinal |
| **EPIRB 406** | Decodifica beacons Cospas-Sarsat de 406 MHz. **7** abre a posição no QR Map na hora |
| **Sonde M10 / MRZ / RS41** | Decodificam radiossondas Meteomodem M10, MRZ-N1/MP3-H1 e Vaisala RS41. Com posição decodificada, **7** abre o QR Map (no lugar do GeoNav do F4HWN, que o KLEANFW não inclui) |
| **Sonde MTS01** | Decodifica radiossondas MTS01 |
| **SSTV** | Recebe imagens SSTV (14 modos) |
| **Spectrum3D** | Espectro em visualização 3D |
| **Jogos e demos** | Breakout, Tetris, Snake, Minesweeper, RapidRoll, SpaceImpact, Cube3D, Plasma. Não vêm no `Apps.zip`: instale-os pelo catálogo do UV Studio |

> [!NOTE]
> **SSTV**, **Sonde M10 / MRZ / RS41**, **Spectrum3D** e **FoxHunt** (em F2A) recebem FM, mas herdam a modulação do VFO selecionado. Abra-os com o VFO em **FM**, não em AM ou USB.
>
> Apps de terceiros funcionam quando os recursos que eles declaram estão disponíveis no firmware.

### 19.3 Apps oficiais do F4HWN v8

O KLEANFW oferece a mesma interface de apps do F4HWN v8 (API 5), e o UV Studio mostra o catálogo dessa versão. Entre as novidades estão o **Spectrum** e o **Sonde** (um só app para M10, M20, MRZ e RS41), o **Bad Apple** e os históricos do **POCSAG RX** e do **ACARS RX**, que continuam lá depois de sair do app ou desligar o rádio.

Quando o UV Studio não consegue ler o catálogo na Internet, ele mostra uma lista mais antiga, sem o Spectrum, o Sonde e o PMR446. Por isso os três também vêm no `Apps.zip`.

| App oficial | No KLEANFW |
|---|---|
| **AirCopy** | Recusado com `CHECK APP/FIRMWARE`: precisa de recursos que não estão neste firmware. Use a versão adaptada (seção 19.5) |
| **APRS** (o que junta tudo num app) | Fecha sozinho. Use a versão adaptada (seção 19.5) ou os apps APRS RX, TX, Edit e DIGI do KLEANFW |
| **FlashMap** | Funciona, mas mostra como livre a área do Messenger e a dos nomes de FM. A versão adaptada (seção 19.5) dá nome às duas |
| **RFLog** | Abre vazio, porque o KLEANFW não mantém esse registro |

- **F Lock** e **TXLock** valem para qualquer app, mesmo que ele não os consulte: fora do permitido, o amplificador do rádio não liga.
- **Beam**: passa um canal de um rádio para outro em 434,5 MHz, entre KLEANFW e F4HWN v8 também. No rádio que recebe, aperte **UP** (`BEAM RX`) e **MENU**; no que envia, **MENU**. Quando aparecer `RECEIVED`, saia com **EXIT** para gravar: o canal vai para a primeira memória livre e já fica na tela, com `TXLock` OFF. É um canal por vez; para receber outro, abra o Beam de novo. Se o F Lock não permitir 434,5 MHz (`GMRS/FRS` e `DISABLE ALL`), o Beam mostra `TX DISABLE` e nada é transmitido.
- **PMR446**: recebe com qualquer F Lock, mas só transmite com `UNLOCK ALL`. Estes rádios não são aprovados para o serviço PMR446: use o app para escutar.
- **EPIRB 406** oficial: **8** e **9**, com **MENU** para confirmar, abrem o **Sig Finder** em 121,5 ou 243 MHz. Ao sair do Sig Finder, o EPIRB 406 volta e o VFO fica como estava; se o rádio estava numa memória, ele termina no modo VFO, com os dados dela. O EPIRB 406 do KLEANFW não tem essas teclas.
- **F+4** e **F+\*** abrem sempre o **Search** do KLEANFW, mesmo com o RFLog ou o Beam oficiais instalados.
- **F+0** abre os apps de FM do KLEANFW. Sem eles, abre o **BroadcastFM** oficial, se estiver instalado.
- **Indicativo**: os apps que transmitem indicativo (Beacon, KISS TNC, CW Mem e, com o indicativo do perfil vazio, APRS TX e APRS DIGI) usam o que foi definido no **CW Mem Edit** oficial, até 10 caracteres. Sem ele, usam o `CllSgn` do Messenger e, por último, a mensagem de boot. O `UVK1` de fábrica não conta como indicativo. O CW Mem Edit não altera o `CllSgn`. Sem indicativo nenhum, o Beacon mostra `Set CllSgn` nas opções com CALL. O pacote de teste do KISS TNC (tecla **2**) só leva indicativos de 1 a 6 letras e números; com qualquer outro, sai `NOCALL`.

### 19.4 Apps instalados com a versão 0.4.7 ou anterior

- Os apps das posições **1 a 48** continuam funcionando, com suas configurações. O rádio os reconhece na primeira vez que liga, sem apagar nada.
- Os das posições **49 a 64** ficam fora da nova área e precisam ser reinstalados.
- **Voltar para a 0.4.7**: os apps que já estavam no rádio funcionam lá também. Os instalados ou atualizados depois precisam ser reinstalados.
- **Multiboot**: todos os firmwares do rádio usam a mesma área de apps. O F4HWN v8 não enxerga os apps instalados com a 0.4.7 e pode gravar outros por cima. O KLEANFW 0.4.7 e o F4HWN v7 não enxergam os apps no formato novo, e instalar por eles pode estragá-los; nesse caso, o app aparece com `CHECK APP/FIRMWARE` e basta reinstalá-lo.

### 19.5 AirCopy, APRS e FlashMap adaptados

Estes três apps do F4HWN têm uma versão para o KLEANFW, com o mesmo nome e `+klean` na versão. Eles vêm no `Apps.zip` e precisam do KLEANFW 0.5.0 ou mais novo. Instale-os como os outros, mas pelo arquivo do zip: o catálogo do UV Studio só tem os oficiais, e cada um substitui o de mesmo nome. No multiboot, o F4HWN recusa o AirCopy e o APRS adaptados.

**AirCopy**: copia canais e configurações de um rádio para outro em 434,5 MHz, com potência LOW1. A cópia **substitui** o que estava no rádio que recebe: faça antes um backup dele com o CHIRP.

1. Abra o AirCopy nos dois rádios. No que vai enviar, aperte **1** para trocar `RX` por `TX`.
2. Com **UP/DOWN**, escolha a mesma opção nos dois: um banco de 128 canais (`1-128` a `897-1024`), `SETTINGS` (configurações) ou `ALL MEM+SET` (tudo).
3. Aperte **MENU** no que recebe e, em seguida, no que envia. Um banco todo diferente leva cerca de 1 minuto; o que já é igual não é enviado nem gravado. Para cancelar, segure **EXIT** por uns 2 segundos.
4. No fim, **EXIT** volta à escolha, onde dá para copiar mais, e outro **EXIT** sai. Se algo foi gravado, a tela mostra `EXIT WILL RESTART` e o rádio reinicia ao sair, para usar os dados novos.

- **Os dois rádios transmitem**, porque o que recebe confirma cada bloco. Se o F Lock não permitir 434,5 MHz (`GMRS/FRS` e `DISABLE ALL`), aparece `TX DENIED: F LOCK`; com a bateria descarregada, `TX DENIED: BATTERY`.
- **Com o F4HWN v8**: os canais podem ser copiados nos dois sentidos, com o AirCopy oficial no F4HWN. Um canal com `No FSK TX` ou `No Roger` (seção 22) chega ao F4HWN sem essas opções e com passo de 12,5 kHz. `SETTINGS` e `ALL MEM+SET` só funcionam entre dois KLEANFW; use a mesma versão nos dois.
- **`SETTINGS` e `ALL MEM+SET` levam também** o **F Lock**, as frequências dos VFOs, os nomes das listas de scan, as estações de FM e o indicativo do CW Mem Edit. Confira o F Lock e o indicativo no rádio que recebeu.
- **Não são copiados** as mensagens e as configurações do Messenger (nem o `CllSgn` e a CryKey), os nomes das estações de FM, as calibrações e os apps. As estações recebidas aparecem com os nomes que o rádio já tinha em cada posição.
- **Não desligue o rádio durante a cópia**: o que estava sendo gravado se perde. Se acontecer, copie de novo.

**APRS**: um só app recebe, transmite a posição, troca mensagens e repete pacotes. Abra-o com o VFO em FM, na frequência de APRS.

- **SIDE1** troca de tela (RX → TX → mensagens). **SIDE2** curto abre o Edit e **SIDE2** segurado abre o DIGI. Preencha primeiro o Edit: o perfil é do próprio app, separado do APRS Edit do KLEANFW.
- **RX**: **1** liga o alto-falante, **2** apaga a lista, **\*** muda a visualização, **7** abre o QR Map e **MENU** abre o GeoNav oficial, se estiverem instalados.
- **TX**: **MENU** transmite a posição e **3** escolhe o intervalo do beacon. **4** liga a confirmação automática das mensagens recebidas (`ACK` na linha de baixo), desligada de fábrica; a escolha fica gravada.
- Ele só recebe, confirma e repete pacotes **enquanto está aberto**. Os 4 últimos pacotes ficam na lista até sair do app.

**FlashMap**: mostra o que ocupa cada parte da Flash externa, agora com as áreas do Messenger e dos nomes de FM.

---

## 20. Multiboot

Permite manter até 5 firmwares no rádio: o slot **M** (0, backup do principal) e os slots **1–4**.

- **Abrir**: segure **MENU** ao ligar.
- **UP/DOWN** escolhe o slot; **MENU** pergunta `Restore …?`; **MENU** de novo grava e reinicia; **EXIT** continua o boot normal.
- A imagem é verificada por CRC antes de apagar a Flash interna.
- No primeiro uso, o firmware principal é copiado para o slot 0 (`Init Main`). **Não desligue o rádio** enquanto aparece `DO NOT POWER OFF`.

### 20.1 Bancos de configuração

- Cada slot usa o próprio banco de configurações (incluindo configurações, rascunhos e CryKey do Messenger e nomes de FM).
- **`SetCfg`** (Channels) associa o slot atual a outro banco (`CFG M`, `CFG 1`–`CFG 4`). Pede `SURE?` e reinicia. Um banco nunca usado começa com os ajustes da primeira instalação (seção 2.3), sem canais além do 1024 e com os VFOs em 400,000 MHz, onde o TX é bloqueado: digite uma frequência para começar.
- **Compartilhados entre slots**: calibração, logo de boot e a área de apps.

### 20.2 Firmware stock da Quansheng num slot

O firmware original da Quansheng também pode ocupar um slot, tanto no
**UV-K1** (stock 7.03.05) quanto no **UV-K5 V3** (stock 7.00.15). Ele não é
distribuído com o KLEANFW: a imagem é gerada a partir do seu próprio arquivo,
informando o modelo do rádio:

```sh
tools/stockpatch/make_multiboot.sh <firmware_original.bin> -m k1     # UV-K1
tools/stockpatch/make_multiboot.sh <firmware_original.bin> -m k5v3   # UV-K5 V3
```

Use sempre a imagem do modelo do rádio: o script recusa o arquivo do outro
modelo. Detalhes no README de `tools/stockpatch/`.

Com essa imagem gravada num slot:

- o stock **passa a ter o seletor**: ligue segurando **MENU** para abri-lo;
- **UP/DOWN** escolhe o slot, **MENU** pergunta `Restore …?`, **MENU** de novo
  grava e reinicia, **EXIT** continua o boot no stock;
- escolher **M** volta para o KLEANFW.

| Slot do stock | Banco de configuração |
|---|---|
| M (0) | 0 — mesma região do Main do KLEANFW |
| 1 | 1 |
| 2 | 2 |
| 3 | 3 |
| 4 | 4 |

O banco é definido pelo **SetCfg** (seção 20.1), então o stock respeita a
mesma associação que o KLEANFW. Calibração, logo de boot e área de apps
continuam compartilhados entre todos os slots.

Na primeira vez que o stock sobe num banco, esse banco recebe uma **cópia da
configuração do Main** (banco 0), e a config que estava nele **se perde**: o
stock trava com a config de outro firmware e não sabe inicializar uma config
apagada. A cópia leva alguns segundos, com a tela ainda apagada, e acontece uma
única vez (**não desligue o rádio nesse intervalo**). A partir daí o banco é do
stock e ele grava só nele. Os ajustes do menu do stock (luz da tela, squelch,
códigos DTMF, scan list etc.) começam nos defaults dele, não nos do KLEANFW.
Para deixar também os VFOs e os canais de exemplo iguais aos de um stock
singleboot, rode uma vez **MENU → RESET → ALL** no stock.

A bateria do stock usa o **BatCal do KLEANFW** (calibração compartilhada,
seção 20.1). A imagem recalcula a partir dele, só em RAM, os limites que o
stock usa para os avisos que bloqueiam o TX:

- **VOL HIGH** acima de 8,90 V, o mesmo limite do KLEANFW;
- **BAT LOW** abaixo de 5,20 V.

Não é preciso refazer o BatCal.

O stock no slot **não fala** (menu VOICE): o pacote de voz de fábrica ficava na
mesma área da memória que o multiboot usa para o marcador e para os apps, e é
apagado na primeira troca de slot. Deixe VOICE em OFF. Se você já gravou o stock direto por
USB, ele rodou sobre a config do Main e pode tê-la alterado.

> [!WARNING]
> Faça um dump completo da SPI (config, calibração e logo) e guarde uma imagem
> **DFU** antes de usar o stock num slot. O stock não tem seletor próprio: o
> que existe nele é o que essa imagem injeta. Sem o seletor, só USB/DFU
> recupera o rádio.

---

## 21. F Lock e menu oculto (Service)

### 21.1 Entrar no menu oculto

1. Desligue o rádio.
2. Segure **PTT + SIDE1** e ligue.
3. O menu abre direto em **All → F Lock**, com a categoria **Service** visível.

O acesso dura até o próximo boot normal.

### 21.2 Itens do Service

| Item | Opções | Padrão | Resumo |
|---|---|---|---|
| **F Lock** | STOCK, GMRS/FRS, DISABLE ALL, UNLOCK ALL | STOCK | Plano de frequências liberadas para TX |
| **350 En** | OFF, ON | ON | Recepção na faixa de 350–400 MHz |
| **BatCal** | 1500–3500 | — | Calibração da leitura de tensão |
| **BatTyp** | 1600mAh K5, 2200mAh K5, 3500mAh K5, 1400mAh K1, 2500mAh K1 | 1600mAh K5 | Tipo de bateria |
| **SetNav** | LEFT RIGHT UV-K1, UP DOWN UV-K5(8) | LEFT RIGHT UV-K1 | Direção das setas |
| **Reset** | VFO, ALL | — | Restaura o rádio |

#### `F Lock`: plano de TX

- **O que faz**: define em quais frequências o rádio pode transmitir. Os planos estão explicados na seção 21.3.
- **Opções**: `STOCK`, `GMRS/FRS`, `DISABLE ALL`, `UNLOCK ALL`. `UNLOCK ALL` pede três confirmações e mostra `READ MANUAL`.
- **Padrão**: STOCK na primeira instalação (vindo do firmware original ou de outro firmware) e depois de `Reset ALL`. Ao atualizar um KLEANFW, o plano escolhido é mantido (o antigo BRASIL vira GMRS/FRS).
- **Atenção**: o plano vale para todos os canais e VFOs; `TXLock = ON` bloqueia um canal mesmo dentro do plano.

#### `350 En`: recepção em 350–400 MHz

- **O que faz**: libera a **recepção** na faixa de 350 a 400 MHz.
- **Opções**: `OFF`, `ON`.
- **Padrão**: ON.
- **Quando mudar**: desligue só se essa faixa causar problemas no seu uso.

#### `BatCal`: calibração da bateria

- **O que faz**: corrige a leitura de tensão da bateria. A primeira linha mostra a tensão calculada e a segunda (`CAL`), o fator de calibração.
- **Opções**: fator de 1500 a 3500.
- **Como usar**:
  1. Meça a tensão da bateria com um multímetro.
  2. Ajuste até a tensão na tela ficar igual à medida. A tecla que aumenta os outros valores do menu aumenta a tensão mostrada; o fator anda no sentido contrário, porque divide a leitura.
  3. Confirme com **MENU**.
- **Atenção**: um fator errado faz o rádio mostrar uma carga errada e pode adiantar ou atrasar o aviso de bateria fraca.

#### `BatTyp`: tipo de bateria

- **O que faz**: escolhe a curva usada para converter a tensão em porcentagem.
- **Opções**: `1600mAh K5`, `2200mAh K5`, `3500mAh K5`, `1400mAh K1`, `2500mAh K1`.
- **Padrão**: 1600mAh K5.
- **Quando mudar**: escolha a bateria que está no rádio. Num UV-K1, use uma das opções `K1`.

#### `SetNav`: direção das setas

- **O que faz**: define se UP/DOWN seguem o padrão do UV-K1 ou do UV-K5 (seção 24.2).
- **Opções**: `LEFT RIGHT UV-K1`, `UP DOWN UV-K5(8)`.
- **Padrão**: LEFT RIGHT UV-K1.
- **Quando mudar**: se as setas parecerem invertidas.

#### `Reset`: restaurar

- **O que faz**: apaga a memória e reinicia o rádio. A seção 21.4 mostra o estado depois do reset.
- **Opções**:
  - `VFO`: apaga os canais e mantém as configurações;
  - `ALL`: apaga canais **e** configurações.
- **Atenção**: as duas opções apagam os canais. Faça backup com o CHIRP antes. O rádio pede `SURE?`.

### 21.3 Planos do F Lock

| Plano | TX permitido |
|---|---|
| **STOCK** | Faixas de TX do UV-K5 original (FCC ID XBPUV-K5 na Lista de Rádios Importados da Anatel): **144–148 MHz**, **220–225 MHz** e **430–440 MHz** (limite superior excluído) |
| **GMRS/FRS** | Só nos canais GMRS/FRS que são de uso geral na Anatel (Ato 14448, Tabela XII): **462,5625–462,7125 MHz** e **467,5625–467,7125 MHz** |
| **DISABLE ALL** | Nenhum TX |
| **UNLOCK ALL** | Todas as bandas suportadas. Exige **três confirmações** (aparece `READ MANUAL`) |

- STOCK cobre 2 m, 1,25 m e 70 cm, faixas de radioamador: transmitir nelas exige licença (COER).
- **GMRS/FRS em NARROW**: nesses canais a Anatel limita a largura ocupada a 12,5 kHz (Ato 14448, item 15.1.4), e o padrão do rádio é WIDE. Programe-os com `W/N = NARROW`: o firmware não faz isso sozinho.
- O firmware não limita a potência. A regra da Anatel é escrita para rádios homologados de uso geral: você é responsável por cumprir as normas.
- Planos antigos (FCC, CE, PMR446 etc.) foram removidos. O valor do antigo BRASIL é carregado como GMRS/FRS; qualquer outro valor desconhecido, como STOCK.

### 21.4 Reset

> [!WARNING]
> **As duas opções de Reset (VFO e ALL) apagam a memória de canais.** ALL também apaga as configurações. Faça backup com o CHIRP antes.

Depois do reset: VFO A = 145,500 MHz, VFO B = 433,500 MHz, ambos em Wide, e `SetNFM = NARROW`. O `ALL` também traz de volta os ajustes da primeira instalação (seção 2.3). O rádio pede `SURE?`, mostra `WAIT!` e reinicia.

---

## 22. Políticas por canal e ícones

Estas políticas valem para **canais de memória** e são configuradas **só pelo CHIRP** (colunas da lista e **Properties → Extra**):

| Política | Efeito |
|---|---|
| **No FSK TX** | Bloqueia Messenger, ACK, PING e PONG neste canal. Voz e recepção FSK continuam |
| **No Roger** | Suprime o Roger/MDC neste canal |

**Ícones na linha do VFO:**

| Ícone | Significado |
|---|---|
| Ondas de rádio | TX FSK (Messenger) permitido neste canal |
| Nota musical | Roger/MDC global ativo e permitido neste canal |
| Onda dupla | Scrambler ligado |
| Cadeado (na borda esquerda da linha do VFO) | TX bloqueado: frequência fora do `F Lock` ou canal com `TXLock = ON`. Não aparece durante a recepção nem no VFO que está transmitindo |

---

## 23. Editor de texto

Usado em `ChName` (10 caracteres), `CllSgn` (6), Messenger Compose (36), nomes de FM e `CryKey` (10).

| Tecla | Função |
|---|---|
| **0** | Espaço |
| **1** | `.` `,` `?` `!` |
| **2–9** | ABC, DEF, GHI, JKL, MNO, PQRS, TUV, WXYZ (toques repetidos trocam a letra; ela é fixada após 800 ms) |
| **Segurar 0–9** | Insere o próprio dígito |
| **\*** | Modo: `ABC` → `abc` → `123` |
| **F** | Apaga o caractere antes do cursor |
| **UP / DOWN** | Move o cursor para a esquerda / direita (inserção no meio do texto) |
| **MENU** | Salva (menu) ou envia (Messenger) |
| **EXIT** | Cancela sem salvar |

---

## 24. Bloqueio de teclado e navegação UV-K1 × UV-K5

### 24.1 Bloqueio

- **Segurar F** bloqueia/desbloqueia. Também pela ação **LOCK KEYPAD** ou pelo bloqueio automático (`KeyLck`).
- Bloqueado, qualquer tecla mostra `UNLOCK KEYBOARD`; SIDE1/SIDE2 também ficam travados.
- `SetLck = KEYS` deixa o PTT livre; `KEYS+PTT` trava o PTT também.

### 24.2 SetNav

O teclado é o mesmo nos dois rádios; muda só a direção das setas, conforme `SetNav` (menu oculto):

- `LEFT RIGHT UV-K1`: valor após o Reset; inverte UP/DOWN na tela principal, nos valores do menu, no Spectrum e nos apps.
- `UP DOWN UV-K5(8)`: direção tradicional do UV-K5.

Se as setas parecerem invertidas, ajuste `SetNav`.

---

## 25. CHIRP

1. Abra o CHIRP e escolha **File → Load Module**.
2. Selecione o `KLEANFW_0.5.4_chirp_module.py` (mesma versão do firmware).
3. Baixe do rádio com **Quansheng → UV-K1 / UV-K5 V3 KLEANFW**.
4. Edite canais, ações de teclas, configurações do Messenger/CALLTX, CryKey, nomes de FM, F Lock, `No FSK TX`, `No Roger`, `Scrambler` (incluindo HOP) e `Compander`.
5. Envie para o rádio e **espere cerca de 2 s** antes de desligá-lo (veja a seção 27.5).

**O que o módulo expõe:**

- 1024 canais de memória;
- grupo GGFW: MsgRx, MsgAck, MsgBeep, MsgLed, CllVol, RngRsp, indicativo, **CryKey** e os 8 rascunhos;
- por canal: TXLock, No FSK TX, No Roger, Scrambler, BusyCL, FreqRev, PTT ID, Compander e listas de scan;
- 48 nomes de FM (15 caracteres);
- **F Lock** com os quatro planos do firmware (STOCK, GMRS/FRS, DISABLE ALL, UNLOCK ALL; UNLOCK ALL só pode ser escolhido no menu do rádio);
- SetNFM e as ações de teclas laterais deste build (inclusive **SCRAMBLE** e **COMPANDER RX**).

> [!WARNING]
> Use só o módulo desta versão: módulos do GOGUFW e de outras versões do KLEANFW não são compatíveis e podem sobrescrever campos.

O módulo CHIRP é licenciado pela GNU GPL v2 ou posterior (`LICENSE-GPL-2.0.txt`), não pela licença Apache do firmware.

**Observações:**

- A **CryKey** diferencia maiúsculas e minúsculas e aceita os mesmos caracteres do editor do rádio (letras, números, espaço e `.,?!`). O rádio passa a usar a chave nova quando reinicia, logo após o envio.
- Uma imagem feita em outro firmware leva junto a versão dele: ao reiniciar, o rádio aplica de novo os ajustes da primeira instalação (seção 2.3).
- `POnMsg` não aparece: a opção foi removida do firmware. As linhas de mensagem continuam editáveis porque os apps APRS as usam como indicativo de reserva.

---

## 26. Dicas e melhores práticas

### Messenger

- **Ligue `MsgAck` nos dois rádios** para ter confirmação de entrega (`+` / `x`).
- **Defina um `CllSgn` único** em cada rádio: com todos em `UVK1`, não dá para saber quem respondeu.
- **Leia ou anote mensagens importantes antes de desligar**: Inbox e Sent não sobrevivem a desligar o rádio.
- **Use os rascunhos** para mensagens frequentes: editar e enviar um rascunho é mais rápido que digitar.
- **Confira o `TO:`** no rodapé antes de enviar: a mensagem vai para o canal exibido.
- **Evite VOX** em rádios que precisam receber mensagens: VOX ligado desativa o RX do Messenger. Num canal HOP o rádio desliga o VOX sozinho.
- **Use FM**: o Messenger não transmite em AM/USB.
- **Grupos grandes**: os atrasos aleatórios de ACK e PONG reduzem colisões, mas evite enviar várias mensagens seguidas sem esperar o ciclo de ACK (até cerca de 12 s).

### Range Check e AUTO CHECK

- Use **SEND PING** para conferir alcance antes de uma atividade em grupo.
- Para monitorar um grupo parado, **5 ou 10 min** no AUTO CHECK equilibram informação e consumo de bateria. 30 s ocupa muito o canal.
- Deixe `RngRsp = ON` nos rádios do grupo; desligue em rádios que não devem revelar presença.

### Criptografia e scrambler

- Combine a mesma **CryKey** em todos os rádios do grupo **antes** da atividade e confira trocando uma mensagem.
- Lembre que indicativo, ACK, PING/PONG e tensão da bateria vão **em claro**.
- **HOP**: aperte o PTT e só fale quando o LED vermelho acender, cerca de 0,8 s depois. Em câmbios longos ele apaga por cerca de 0,3 s aos 8 s e depois a cada 16 s: espere ele voltar.
- Quem entra no meio de um câmbio HOP ouve embaralhado por até 16 s: isso é normal.
- Com **scrambler fixo** em N/N+, portadoras altas (como 3200 Hz) cortam os graves da voz: prefira as mais baixas ou use Wide. O **HOP** não tem esse problema, porque opera sempre em Wide, mas ocupa um canal de 25 kHz mesmo num canal programado como N/N+.

### Operação geral

- **Espere cerca de 2 s antes de desligar** depois de mudar algo: as alterações são gravadas de uma vez após uma pausa (seção 27.5).
- **Faça backup com o CHIRP** antes de atualizar, de usar `Reset` e de mexer em `SetCfg`.
- Use **Narrow (12,5 kHz)** quando o grupo usa canais de 12,5 kHz; Wide é o padrão. N+ não melhora o alcance e reduz o desvio de TX.
- Use **`ChDisp = NAME+FREQ`** para ver o nome e a frequência do canal ao mesmo tempo.
- Grave as frequências do grupo em canais de memória e use **listas de scan** (`ChList`) para separar grupos de canais.
- Use **PriCh1/PriCh2** com Full Watch para nunca perder o canal principal do grupo.
- Use **Search + SAVE** para gravar rapidamente frequência e tom de um rádio desconhecido.
- Instale `FMVFO.app` e `FMMemory.app` **juntos** e da mesma versão. Só com o `FMVFO.app`, o rádio FM funciona no VFO, mas não abre as memórias.

---

## 27. Otimizações

### 27.1 Bateria

| Ajuste | Recomendação |
|---|---|
| `BatSav` | Mantenha 1:4 ou 1:5 em escuta longa. O WAKE do Messenger acorda rádios em economia. Em canal HOP a economia fica suspensa |
| `BLTime` | 10–30 s; use **F+8** para acender sob demanda |
| `BLMax` | O padrão (1) é o que menos gasta: aumente só o necessário para ler a tela |
| `BLTxRx` | OFF ou só RX se não precisar da luz no TX |
| `SetOff` | Ative o modo sono (30 min–1 h) para rádios esquecidos ligados |
| `Power` | Use a menor potência que dá o alcance: LOW em curta distância, HIGH só quando necessário |
| AUTO CHECK | Intervalos longos (5–10 min) |
| `MsgLed` | OFF economiza um pouco em espera prolongada |

### 27.2 Alcance e qualidade de áudio

- **Squelch**: `Sql` baixo (1–2) ouve sinais fracos; aumente se houver ruído.
- **A mesma largura (`W/N`)** em todos os rádios do grupo evita voz baixa ou distorcida (seção 13).
- `SetRxA`: experimente **CLEAN** ou **MID** para inteligibilidade; **BOOST/MAX** em ambiente ruidoso.
- `Mic`: ajuste com o `MicBar` ligado; o áudio não deve encostar no fim da barra.
- `STE = ON` e `RP STE` removem o ruído de cauda.
- Use o **Spectrum** para escolher um canal livre antes de uma atividade.

### 27.3 Confiabilidade do Messenger

- Mantenha **MsgRx = ON** e **VOX = OFF** em todos os rádios.
- Em canais muito movimentados, use `BusyCL` e espere o canal liberar; o Messenger adia retentativas com o canal ocupado.
- Se usar Dual/Full Watch, coloque o canal de mensagens como principal ou prioritário.
- Bateria fraca bloqueia o FSK: carregue antes de atividades longas.

### 27.4 Scan

- `SetScn = FAST` acelera a varredura (com risco de perder sinais muito curtos).
- Use listas pequenas e exclua canais ruidosos com **MENU segurado**.
- `ScnRev = CARRIER` (padrão 3,5 s) retoma assim que o sinal some; `TIMEOUT` é melhor para ouvir câmbios com pausas.

---

### 27.5 Memória Flash (desgaste)

A memória Flash do rádio suporta um número limitado de apagamentos por setor. O firmware reduz esse desgaste assim:

- **Gravação adiada**: as alterações ficam num cache e são gravadas de uma vez **cerca de 2 s após a última mudança**, com o rádio parado (fora de RX/TX, troca de mensagens ou sessão HOP), ou antes: ao **sair do menu** (no próximo instante parado), ao trocar de área da memória, reiniciar, abrir um app ou o Spectrum. Sintonizar com UP/DOWN, digitar uma frequência, trocar canais ou mudar vários itens do menu em sequência custa um único apagamento.
- **Upload do CHIRP**: cerca de um apagamento por setor, em vez de um a cada 8 bytes.
- **Messenger e AUTO CHECK**: o número das mensagens é reservado em blocos de 64, então enviar mensagens ou PINGs (inclusive o AUTO CHECK de 30 s) quase não grava na Flash.
- **Mute**: o volume salvo é sempre o volume real, nunca o 0 do mudo.

> [!IMPORTANT]
> Ao sair do menu, as mudanças são gravadas logo em seguida (se o rádio não estiver recebendo ou transmitindo). Nas demais mudanças (fora do menu, ou durante uma recepção), **espere cerca de 2 s com o rádio parado antes de desligá-lo**. Se desligar antes, essa última mudança se perde, mas o restante da memória continua íntegro.

## 28. Solução de problemas

| Sintoma | Causa provável | Solução |
|---|---|---|
| `TX BLOCKED` no Messenger | Veja a tabela da seção 9.6 | Corrija o motivo exibido |
| Rádio não transmite voz | Frequência fora do plano do F Lock (STOCK por padrão) | Ajuste `F Lock` (seção 21) ou `TXLock` do canal |
| Mensagens não chegam | MsgRx OFF, VOX ON, CryKey diferente, No FSK TX, canais diferentes | Confira MsgRx/VOX/CryKey e use o mesmo canal |
| Sempre `?` em Sent | `MsgAck` OFF no remetente | Ligue `MsgAck` |
| Sempre `x` em Sent | `MsgAck` OFF no receptor, CryKey diferente ou fora de alcance | Ligue `MsgAck` no receptor, confira a CryKey, faça um SEND PING |
| Mensagens sumiram | Inbox/Sent ficam só na RAM | Comportamento normal após desligar |
| VFO em `NAR` ou `N` sem você ter escolhido | Até a versão 0.5.0, uma tecla apertada enquanto uma mensagem chegava podia gravar o VFO como estreito | Ajuste `W/N` para WIDE de novo |
| Última configuração não ficou salva | Rádio desligado menos de 2 s após a mudança | Espere cerca de 2 s antes de desligar |
| Áudio picota e o LED verde apaga num sinal forte de repetidora | `STE` ON detectando em falso o fim de transmissão | Use `STE` OFF nesse canal (e `RP STE` para a cauda da repetidora) |
| Tons/offset sumiram ao digitar uma frequência | Frequência digitada entra em simplex limpo | Configure tons e offset depois de digitar, ou use F+1 a partir de um canal |
| HOP sai embaralhado | Receptor perdeu o burst (entrou no meio do câmbio), ou entrou no canal HOP durante um câmbio com MsgRx OFF ou VOX ON gravados (o rádio só os ajusta quando o RX acaba) | Confira os requisitos da seção 12.3 e espere o próximo resync (até 16 s) |
| HOP sai mudo (ou embaralhado) o câmbio todo | CryKey diferente, sinal fraco (os dois bursts do início chegaram com erros), firmware de versão anterior em um dos rádios (outra sequência de HOP), ou canal do receptor fora de HOP (Scramb ≠ HOP) com MsgRx ON: o burst é tratado como mensagem e o áudio costuma ficar mudo até o sinal acabar (com CTCSS/DCS no receptor pode sair embaralhado) | Use a mesma CryKey, a mesma versão do firmware e Scramb = HOP no canal de RX |
| Uma resposta sem scrambler sai embaralhada logo depois de um câmbio HOP | Ela começou menos de 0,5 s depois do câmbio, ou o fim do câmbio não chegou ao receptor: sinal que sumiu antes, outro rádio na versão 0.5.3 ou anterior com `STE` OFF, ou repetidora | Quem responde deve esperar uns 2 s. Para ouvir uma resposta que já começou, segure SIDE1 duas vezes (ação **SCRAMBLE**), como explica a seção 12.3 |
| Início da fala cortado no HOP | Mic mudo durante os dois bursts do início | Só fale quando o LED vermelho acender, cerca de 0,8 s após o PTT |
| F+0 não abre nada (com `Beep` ON, dá bipe duplo) | Faltam `FMVFO.app` / `FMMemory.app` | Instale os dois |
| F+4 / F+\* não abrem nada (com `Beep` ON, dão bipe duplo) | Falta `Search.app` | Instale-o |
| `APP ERROR` ao abrir um app | App da API antiga, danificado ou que precisa de um recurso ausente (ex.: o AirCopy oficial) | Instale a versão compatível; veja as exceções na seção 19.3 |
| AirCopy mostra `TRANSFER FAILED` | Opções diferentes nos dois rádios, `SETTINGS` ou `ALL MEM+SET` entre KLEANFW e F4HWN, ou sinal fraco | Escolha a mesma opção nos dois, aproxime os rádios e repita: o que já foi copiado não é enviado de novo |
| O UV Studio oferece **Atualizar** para um app do KLEANFW, ou mostra o EPIRB 406 como incompatível | O app veio de um `Apps.zip` da 0.5.0 ou anterior, com `-klean` na versão, que o UV Studio compara com a do app oficial | Não aceite a troca. Instale de novo o app do `Apps.zip` atual: ele é o mesmo, só muda o texto da versão |
| Faltam apps depois de atualizar | Estavam nas posições 49 a 64 da versão anterior | Reinstale-os (seção 19.4) |
| Setas invertidas | `SetNav` | Ajuste no menu oculto |
| Não acho o HEARD | Sem atalho de teclado | Atribua a ação HEARD a uma tecla lateral |
| Service não aparece no menu | Boot normal | Ligue segurando PTT + SIDE1 |
| Configurações "sumiram" após trocar de slot | Cada slot tem seu banco | Use `SetCfg` para escolher o banco |
| Luz da tela muito fraca | `BLMax` = 1 (o padrão) é o nível mais fraco | Aumente o `BLMax` (Display) |
| Tela escura ou clara demais | `SetCtr` / `SetInv` | Ajuste o contraste |

---

## 29. Compilar a partir do código

### 29.1 Firmware

As imagens de release são compiladas em Docker: `./compile-with-docker.sh` (só o firmware) ou `./build-all.sh` (firmware, todos os apps e verificação do módulo CHIRP, tudo em `build/dist/`).

Sem Docker, requer CMake, Ninja e `arm-none-eabi-gcc`:

```bash
cmake --preset Fusion --fresh
cmake --build --preset Fusion
```

Saída em `build/Fusion/`: `kleanfw.bin` e a imagem multiboot `f4hwn.kleanfw.v0.5.4.bin`.

Veja também `BUILD_WITH_VSCODE.md`, `BUILD_VSCODE_MAC.md` e `compile-with-docker.sh` (build em Docker).

### 29.2 Apps

Cada app em `App/apps/<nome>/` tem um `build.sh` que gera o `.app`. Exemplos:

- `App/apps/fm` → `FMVFO.app`
- `App/apps/fmmemory` → `FMMemory.app`
- `App/apps/search` → `Search.app`

Cada app tem no máximo 4 KiB de código, ou até 64 páginas de 4 KiB se for paginado: uma parte fica na RAM e as outras são carregadas quando necessárias (veja `App/apps/app_api.h`).

Os apps do F4HWN v8 são gerados com `tools/f4hwn_apps/build.sh <pasta do repositório do F4HWN>` (requer Docker). São 50, incluindo o AirCopy, o APRS e o FlashMap adaptados (seção 19.5), que também vêm no `Apps.zip` do release, e ficam em `build/Apps-F4HWN/`. Detalhes em `tools/f4hwn_apps/README.md`.

Para instalar pela linha de comando, com o rádio ligado e o cabo USB: `python3 App/apps/install_app.py /dev/ttyACM0 build/Apps/<Nome>.app` (`--list` mostra os apps instalados; no Windows, a porta é `COMn`).

### 29.3 Espaço e otimizações de build

A Flash interna é de **120.832 bytes**, e a versão 0.5.4 usa **119.336 bytes** (incluindo os 920 bytes do stub do multiboot): restam **1.496 bytes**. Recursos novos precisam liberar espaço.

Técnicas já usadas no projeto:

- **LTO** com uma única partição.
- Flags de release `-fno-tree-ch -fno-ssa-phiopt` (cerca de −276 bytes). O `mb_flash.c` restaura essas passagens para o stub do multiboot continuar idêntico byte a byte.
- Recursos grandes movidos para **apps overlay** (FM, Search).
- Recursos desligados no Fusion para liberar Flash/RAM: K5Viewer, RF Log Lite, Audio Scope, barra de progresso do scan (`SCAN_PROGRESS`), AirCopy (há um app, seção 19.5), NOAA, Voice, Alarm, TX1750, DTMF Calling e Resume State (retomar scan/Spectrum/FM ao ligar).
- Memória do Spectrum alocada só enquanto ele está aberto.
- Gravação adiada na Flash SPI (seção 27.5): o driver `App/driver/py25q16.c` mantém o setor alterado no cache e chama `PY25Q16_Flush()` no tick ocioso de 2 s, ao trocar de setor e antes de reset, troca de banco, apps, Spectrum e multiboot. Código novo que reinicie o rádio ou reaproveite o cache deve chamar `PY25Q16_Flush()` antes.
- Pilha mínima de **4 KiB** verificada no link. A RAM está praticamente cheia (15.768 de 16.384 bytes no link, com a reserva de pilha), então evite novos buffers globais.

Os recursos ficam em flags `ENABLE_*` no `CMakePresets.json`. Para liberar espaço, desligue os que você não usa no preset `Fusion` (por exemplo `ENABLE_GOGUFW_CALLTX` ou `ENABLE_FEAT_F4HWN_SCAN_RSSI`) e recompile. Se a imagem não couber ou não diminuir, rode `tools/layout_globals.py` (requer Docker) e recompile: ele refaz a ordem das variáveis na RAM para as opções escolhidas, o que pode poupar centenas de bytes.

---

## 30. Avisos legais e licenças

- **Sem garantia.** O KLEANFW é fornecido "NO ESTADO EM QUE SE ENCONTRA", sem garantias ou condições de qualquer tipo, e os autores não respondem por danos (Licença Apache 2.0, seções 7 e 8). Gravar firmware customizado pode inutilizar o rádio ou apagar a calibração. Faça backup do rádio e da calibração e tenha uma imagem DFU de recuperação.
- **Sem afiliação.** O KLEANFW é um projeto independente, sem afiliação, patrocínio ou endosso do Gogu-Qs, do Armel / F4HWN, da Quansheng ou de qualquer outro projeto citado. Quansheng, UV-K1 e UV-K5 são marcas de seus donos, e GOGUFW é o nome do projeto do Gogu-Qs. Esses nomes aparecem só para indicar a origem do código e o hardware suportado.
- **Regulamentação.** Você é responsável por cumprir as regras de licenciamento, frequência, potência, emissão e certificação de equipamentos do seu país. Um firmware modificado pode invalidar a homologação do rádio (por exemplo, na Anatel). `F Lock = UNLOCK ALL` permite TX fora das frequências em que você está autorizado a transmitir.
- **Scrambler e criptografia.** Transmissões codificadas para ocultar o significado são proibidas no serviço de radioamador pelas normas nacionais da maioria dos países (por exemplo, FCC 47 CFR §97.113(a)(4) nos EUA) e, entre países, pelo Regulamento de Radiocomunicações da UIT (Artigo 25.2A). Também são restritas em muitos outros serviços. No Brasil, consulte o regulamento da Anatel para o serviço que você usa. Use o scrambler, o HOP e a CryKey só onde forem permitidos. Nenhum deles dá segurança: o HOP é uma inversão de espectro com salto, e a criptografia do Messenger não tem autenticação.
- **Software criptográfico.** O firmware contém criptografia (XTEA). Verifique as leis do seu país sobre uso, importação e exportação.
- **Licenças.** O firmware é distribuído pela [Licença Apache 2.0](LICENSE), e o arquivo [NOTICE](NOTICE) deve acompanhar qualquer redistribuição. Os arquivos alterados pelo KLEANFW trazem o aviso "Modified by AislanJefferson for KLEANFW". O módulo CHIRP é GPL v2 ou posterior ([LICENSE-GPL-2.0.txt](LICENSE-GPL-2.0.txt)). CMSIS e CherryUSB (Apache-2.0) e o printf de mpaland (MIT) mantêm as próprias licenças.
