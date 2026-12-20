# Mystic Palace per ScummVM

Motore ScummVM per l'edizione originale PC Windows di **Mystic Palace (1998)**. Legge direttamente i file del gioco e interpreta gli script ActionPack 2.50. I file originali del gioco servono per giocare.

## Compilazione e avvio su Windows

1. Prepara un checkout dei sorgenti ScummVM. La base verificata è il commit `d617f8a80d980ecfd722c87968427892c9eda0e9`.
2. Copia [il modulo](engines/mysticpalace/) nella directory `engines/mysticpalace/` di quel checkout.
3. Dalla radice del checkout ScummVM, con MSYS2 MINGW64, SDL2 e gli strumenti di compilazione installati, esegui i comandi seguenti.

```sh
./configure --host=x86_64-w64-mingw32 --disable-all-engines \
  --enable-engine=mysticpalace --disable-detection-full --disable-debug
make -j8 AR="ar cr" RANLIB=ranlib STRIP=strip WINDRES=windres
```

Apri `scummvm.exe` e scegli **Aggiungi gioco**. Seleziona la directory originale che contiene `Mystery.ged` e la sottocartella `Mystery`. Il motore usa direttamente la struttura del CD. ScummVM mostra un avviso di supporto sperimentale.

Premi **F5** per aprire il menu ScummVM e accedere ai salvataggi durante la partita. È possibile caricare uno slot anche dal menu originale del gioco.

## Stato verificato

- Una partita nuova è stata completata a velocità normale, con tutte e dodici le porte, l'enigma finale e l'intero filmato conclusivo. Lo stesso percorso è stato ripetuto a schermo intero su SDL Windows con l'orologio di prova a velocità tripla.
- Un replay successivo ha verificato tutti e tredici gli enigmi e otto reset. Il motore corregge il reset di Turm quando il giocatore ha un disco in mano e il mescolamento di Fall che poteva generare griglie insolubili. Per una vecchia partita salvata con una griglia insolubile in Fall, usa il pulsante di reset dell'enigma.
- Sono stati provati salvataggi durante l'introduzione, con una tessera in mano in Buchst e con un timer attivo in Laeufer. È compatibile anche con gli slot MPAL v1 del motore.
- Restano da estendere il confronto con l'eseguibile originale e le prove dei salvataggi e degli esiti negativi negli altri enigmi.
