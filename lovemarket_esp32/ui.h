#pragma once
#include <Arduino.h>
#include "model.h"

// Échappement HTML (équivalent <%= %> EJS)
String esc(const String& raw);

// Badge d'intensité et trio de jauges coopératives
String pointsBadge(int points);
String coupleProgressionHint();
String gaugePanel();

// Options des catégories (stockées dans data.json, gérées dans l'admin)
String categoryOptions(const String& selected = "");

// Icône fine associée à une catégorie (noms par défaut ; étincelle générique sinon)
String categoryIcon(const String& name);

// Bibliothèque de vignettes d'envies — dessins fins 24x24 embarqués, choisis à
// la création (persistés dans Wish.icon). Une section charnelle est prévue :
// suggestive et élégante, jamais explicite.
int wishIconCount();
String wishIconId(int index);     // identifiant court ("" si hors bornes)
String wishIconLabel(int index);  // libellé français ("" si hors bornes)
String wishIconSvg(int index);    // SVG complet ("" si hors bornes)
String wishIcon(const String& id, const String& category); // vignette choisie, icône de catégorie sinon
String sanitizeWishIcon(const String& id);                 // id validé contre la bibliothèque ("" sinon)
String wishHead(const Wish& w);   // en-tête de carte : pastille vignette + titre
String wishListItem(const Wish& w); // ligne compacte : vignette, titre, points, bouton de détail

// Page complète avec layout (topbar + nav basse mobile + main) — layout.ejs
// Les badges de notifications sont calculés pour l'utilisateur courant
// (Ses envies / Nos échanges).
String renderPage(const String& title, const String& currentPath, const String& userId,
                  const String& userDisplayName, bool isAdmin, const String& bodyHtml);

// Page autonome sans layout (login, 404)
String renderBarePage(const String& headHtml, const String& bodyHtml);

// CSS et favicon embarqués dans le firmware (aucun upload LittleFS requis)
extern const char LM_STYLE_CSS[];    // PROGMEM
extern const char LM_FAVICON_SVG[];  // PROGMEM
