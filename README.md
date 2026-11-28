# MBStudio91 OTTO

Synth FM a 8 operatori in stile MBStudio91, per Mac, Windows e Linux (VST3, AU su Mac, app autonoma).

Il motore è scritto da zero: 8 operatori, 16 voci, 48 algoritmi, inviluppo a 4 rate e 4 livelli per operatore, pitch EG, LFO con sei forme d'onda, chorus e riverbero stereo. In uscita c'è un limitatore con anticipo di 1,5 ms che tiene il picco a -1 dBFS anche con 16 note suonate forte: interviene solo sugli accordi pieni e non taglia l'onda. L'idea degli otto operatori viene dai synth FM di nuova generazione, ma suoni, algoritmi 33-48 e pannello sono originali.

## Scaricare

Le versioni compilate le prepara GitHub a ogni aggiornamento, nella pagina [Releases](../../releases/latest).

| File | Cosa contiene |
|---|---|
| OTTO-VST3-mac.zip | plugin VST3 per Mac (Apple Silicon e Intel) |
| OTTO-AU-mac.zip | plugin Audio Unit per Mac |
| OTTO-App-mac.zip | versione autonoma per Mac |
| OTTO-VST3-win.zip | plugin VST3 per Windows 64 bit |
| OTTO-App-win.zip | versione autonoma per Windows |
| OTTO-VST3-linux.zip / OTTO-App-linux.zip | Linux 64 bit |

Su Mac il plugin non è firmato da Apple. Dopo averlo copiato, nel Terminale:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OTTO.vst3 ~/Library/Audio/Plug-Ins/Components/OTTO.component /Applications/OTTO.app
```

## Il pannello

- **ALGORITMO**: lo schema di come gli operatori si modulano. In basso le portanti, che si sentono; sopra i modulatori. Il quadratino col ritorno indica il feedback.
- **OPERATORI**: i tasti 1-8 scelgono l'operatore da modificare, ON lo accende o lo spegne, il fader è il livello d'uscita.
- **OPERATORE n**: forma d'onda (SINE, HALF, ABS, ALT), FIXED per una frequenza fissa invece del rapporto, COARSE e FINE per il rapporto, DETUNE, sensibilità alla dinamica, scala dei tempi e del livello sulla tastiera, sensibilità all'LFO d'ampiezza.
- **INVILUPPO**: rate e livelli dell'operatore scelto, col disegno della curva.
- **COMUNI, LFO, PITCH EG, EFFETTI**: algoritmo, feedback, trasposizione, vibrato e tremolo, inviluppo dell'intonazione, chorus, riverbero e volume.
- **PANIC** spegne subito tutte le note.

## Icona

L'icona delle app la genera `Assets/brand/make_icon.py` (Python con Pillow) a partire dal marchio e dai font del kit MBStudioUI.

## Algoritmi

Gli algoritmi 1-32 seguono la disposizione classica a sei operatori, con in più la coppia 8 → 7 (7 portante). Gli algoritmi 33-48 sono pensati per otto operatori: pila da otto, due pile da quattro, quattro coppie, organo additivo a otto registri, un modulatore su sette portanti, rami e diamanti.

## Banchi DX7

CARICA .SYX legge un banco DX7 da 32 voci (file `.syx` da 4104 byte). Le voci finiscono sugli operatori 1-6, con 7 e 8 spenti, e compaiono nel menu dei preset sotto "BANCO DX7". Il banco caricato viene salvato nel progetto della DAW. La scala del livello sulla tastiera è approssimata, quindi alcune voci possono suonare un po' diverse dall'originale.

I banchi non sono inclusi: si usano i propri.

## Compilare in locale

Serve CMake 3.22 o successivo; JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target OTTO_VST3 OTTO_Standalone
```

`otto_render` prova il motore senza JUCE: suona un accordo con ognuno dei 48 algoritmi e scrive un WAV.

## Licenza

GPL v3. Font del kit MBStudioUI con le rispettive licenze libere nella cartella `MBStudioUI`.
