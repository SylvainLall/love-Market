#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Banque d'inspiration locale (PROGMEM) — idées pré-écrites pour remplir le
// formulaire d'envie sans page blanche. Aucun réseau ni stockage requis.
// ---------------------------------------------------------------------------
int ideasCount();
String ideaTitle(int index);     // "" si index hors bornes
String ideaCategory(int index);  // catégorie par défaut associée
