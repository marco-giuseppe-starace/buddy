#pragma once
#include <stdint.h>
// Buddy da accudire: fame, sonno, bagnetto, gioco. Quattro tasti nella fascia nera a sinistra + la luna della modalita' notte.
enum { C_FAME, C_SONNO, C_BAGNO, C_GIOCO, C_QUANTI };
void curaGiro(bool visibile);          // da chiamare sempre: fa crescere i bisogni
bool curaDraw(int y);                  // true = ha disegnato lui (richiesta o scenetta in corso)
bool curaTocco(int x, int y);          // true = tocco usato da lui
const char *curaTesto();               // frase nella parte bassa, "" = niente
bool curaCambiata(); bool curaNanna();   // sta dormendo sotto la copertina
void curaTogliMargine(); void curaInizia(int k); void curaBisogno(int k, int v); void curaPresenza();
bool curaVista();                      // Buddy e' sullo schermo
bool notte();                          // 23-8 con la modalita' notte accesa: dorme e non parla
bool notteAttiva(); void notteCambia();
// dalla piattaforma
int toccoMargine();                    // -1, oppure altezza del tocco nella fascia a sinistra
bool dito(float &x, float &y); void ditoFintoA(float x, float y);
void margine(uint16_t *px, int w, int h, bool visibile);
