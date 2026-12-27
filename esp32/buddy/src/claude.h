#pragma once
#include <Arduino.h>
enum Mood : uint8_t { M_SLEEP, M_IDLE, M_BUSY, M_ATTENTION, M_CELEBRATE, M_DIZZY, M_HEART,
                      M_HOT, M_SPIRAL, M_COOL, M_TURBO, M_DOWN,                  // reazioni al PC
                      M_ANGRY, M_WINK, M_SUSPECT, M_SURPRISE, M_GIGGLE, M_YAWN, M_DANCE,  // carattere
                      M_COUNT };
constexpr int FACE_W = 320, FACE_H = 160, FACE_SMALL_H = 64;
void faceOpen();
void faceClose();
void faceDraw(uint8_t mood, int y, bool small);
void raceDraw(int y);            // gara di auto, nello stesso riquadro della faccia
void raceForce(int shot);       // sceglie l'inquadratura (-1 = automatica), per i test
float raceFps();
bool raceMusic();               // c'e' musica in questo momento
void sceneForce(int shot);      // mostra la gara (-1 = Buddy), per i test
void faceShot();                // invia l'immagine via USB, per i test

void claudeInit();              // avvia il Bluetooth
void claudePoll();              // legge i messaggi in arrivo
void claudeLine(const char *);  // una riga JSON (anche da USB, per i test)
void vscodeLine(const char *);  // V;sessioni;al lavoro;in attesa;finite;strumento
void pcData(float cpu, float cpuT, float gpu, float gpuT, float ramPct, float downMB, int hour);
void musicLine(const char *);     // A;livello;battito;voce (livello -1 = finita)
extern bool danceVoice;          // qualcuno sta cantando
extern float danceLevel;         // 0-1, volume della musica
extern uint32_t danceBeat, danceCount;  // ultimo battito e quanti finora
void tokenLine(const char *);     // K;token di Claude Code oggi
void songLine(const char *);      // N;titolo del brano
void barShot();                  // fotografa la parte bassa del display, per i test
void claudeForce(int mood);     // mostra un'espressione per 5 s, per i test
bool claudeLive();              // app di Claude collegata
uint32_t claudeUrgent();        // 0 = niente; cambia a ogni nuovo permesso o codice
void claudeOpen();              // entra nella pagina
void claudeClose();
void claudeDraw();              // da chiamare spesso mentre la pagina e' aperta
void claudeTap(int x, int y);   // tocco sotto l'intestazione
