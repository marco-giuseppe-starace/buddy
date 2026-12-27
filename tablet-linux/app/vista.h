#pragma once
// La vista di Buddy: il programma "occhi" dice solo dov'e' il viso, mai chi e'. Occhi chiusi = fotocamera senza corrente.
void vistaGiro(bool serve);           // serve = Buddy e' sullo schermo
bool vistaAperta(); void vistaCambia(); // il tasto con l'occhio nel Menu
bool vistaAccesa();                   // fotocamera davvero in funzione (spia in alto)
void vistaRiparti();                  // schermo girato
bool vistaVede(float &dx, float &dy); // spostamento degli occhi per guardarti
int vistaFatto();                     // 0 niente, 1 e' arrivato qualcuno, 2 e' tornato dopo poco, 3 cucu', 4 vicinissimo
unsigned vistaAssente();              // da quanti ms non c'e' nessuno (0 = non lo sa)
void vistaIcona(float x, float y, float k, bool aperto, unsigned short c, unsigned short fondo);
