#pragma once
enum { V_PARLOTTA, V_EVVIVA, V_RISATA, V_STUPORE, V_CARICA, V_GNAM, V_PERNACCHIA, V_CANTA, V_STARNUTO, V_UFFA, V_DOMANDA, V_RABBIA, V_TOCCO, V_PLIN, V_ECO,
  V_FAME, V_SONNO, V_BAGNO, V_GIOCA, V_GRAZIE, V_PIENO, V_PULITO, V_SVEGLIA, V_BUSSA, V_RONFA, V_QUANTE };
bool voce(int k, bool force = false);   // force: subito, interrompendo quello che sta dicendo
int voceVolume(); void voceImposta(int v);   // 0-10
 bool voceGiro(); int bocca(); 
// Pappagallo: ascolta finche' il dito resta giu', poi ripete. Tutto in memoria, niente su disco ne' in rete.
bool ascoltoInizia(); void ascoltoFine(); int ascoltoStato();   // 0 niente, 1 si prepara, 2 ascolta, 3 ripete
int orecchio();   // volume sentito 0-100
int voceFile(const char *dir);
