#include "ui.h"
#include "model.h"

// ---------------------------------------------------------------------------
// Échappement HTML — équivalent des <%= %> EJS
// ---------------------------------------------------------------------------
String esc(const String& raw) {
  String out;
  out.reserve(raw.length() + 16);
  for (size_t i = 0; i < raw.length(); i++) {
    char c = raw.charAt(i);
    switch (c) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += c;        break;
    }
  }
  return out;
}

static const char IC_HEART[] =   // Accueil — cœur
  R"SVG(<path d="M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z"/>)SVG";

// ---------------------------------------------------------------------------
// Intensité d'une envie et jauges accessibles
// ---------------------------------------------------------------------------
String pointsBadge(int points) {
  if (points < 1) points = 1;
  if (points > MAX_WISH_POINTS) points = MAX_WISH_POINTS;
  return String("<span class=\"points-badge\">") + String(points) +
         (points == 1 ? String(" point") : String(" points")) + "</span>";
}

static String gaugeBar(const String& label, const String& description, int value,
                       const String& colorClass) {
  if (value < 0) value = 0;
  if (value > 100) value = 100;
  String s = "<div class=\"gauge-row \"" + colorClass + "\">\n";
  s += "<div class=\"gauge-label\"><span>" + label + "</span><strong>" + String(value) + " %</strong></div>\n";
  s += "<div class=\"progress gauge-progress\" role=\"progressbar\" aria-label=\"" + label +
       "\" aria-valuemin=\"0\" aria-valuemax=\"100\" aria-valuenow=\"" + String(value) + "\">";
  s += "<div class=\"progress-fill\" style=\"width:" + String(value) + "%\"></div></div>\n";
  s += "<small>" + description + "</small>\n</div>\n";
  return s;
}

String coupleProgressionHint() {
  int multiplier = g_gaugeSettings.coupleMultiplier;
  if (multiplier <= 0) {
    return "Les échanges ne font pas progresser Notre Couple (coefficient à 0).";
  }
  String hint = "Chaque point échangé ajoute " + String(multiplier) +
                " % à Notre Couple";
  int points = (100 + multiplier - 1) / multiplier;
  if (100 % multiplier == 0) {
    hint += " (" + String(points) + (points == 1 ? " point" : " points") + " = 100 %)";
  } else {
    hint += " (" + String(points) + " points pour atteindre 100 %)";
  }
  return hint + ".";
}

String gaugePanel() {
  String s = "<section class=\"gauges card\" aria-label=\"Nos trois jauges\">\n";
  s += "<div class=\"gauges-heading\"><span>Notre équilibre</span><small>sur 100</small></div>\n";
  s += gaugeBar("Notre Couple", coupleProgressionHint(), g_gauges.couple, "gauge-couple");
  s += gaugeBar("Lui", "L'équilibre des efforts de Sylvain.", g_gauges.him, "gauge-him");
  s += gaugeBar("Elle", "L'équilibre des efforts d'Alice.", g_gauges.her, "gauge-her");
  s += "</section>\n";
  return s;
}

// ---------------------------------------------------------------------------
// Options des catégories (source : g_categories, gérées dans l'admin)
// ---------------------------------------------------------------------------
String categoryOptions(const String& selected) {
  String out = "<option value=\"\"";
  if (selected.isEmpty()) out += " selected";
  out += ">Sans catégorie</option>\n";
  for (auto& c : g_categories) {
    out += "<option value=\"" + esc(c.name) + "\"";
    if (c.name == selected) out += " selected";
    out += ">" + esc(c.name) + "</option>";
  }
  return out;
}

// ---------------------------------------------------------------------------
// Layout — topbar discrète + navigation basse mobile-first (5 rubriques)
// ---------------------------------------------------------------------------
static String navClass(const String& currentPath, const char* path) {
  return (currentPath == path) ? "nav-active" : "";
}

// ---------------------------------------------------------------------------
// Icônes SVG en trait fin (24×24, stroke = couleur du texte parent) — aucun
// emoji : rendu net à toute densité d'écran, teintable par la palette.
// ---------------------------------------------------------------------------
static const char SVG_OPEN[] =
  R"SVG(<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">)SVG";
static const char SVG_CLOSE[] = "</svg>";

static const char IC_SPARKLE[] = // Catégories personnalisées — étincelles
  R"SVG(<path d="M12 3l1.9 5.1L19 10l-5.1 1.9L12 17l-1.9-5.1L5 10l5.1-1.9L12 3z"/><path d="M19 15l.7 1.8 1.8.7-1.8.7-.7 1.8-.7-1.8-1.8-.7 1.8-.7.7-1.8z"/>)SVG";
static const char IC_GIFT[] =    // Surprises et sorties — cadeau
  R"SVG(<polyline points="20 12 20 22 4 22 4 12"/><rect x="2" y="7" width="20" height="5" rx="1"/><line x1="12" y1="22" x2="12" y2="7"/><path d="M12 7H7.5a2.5 2.5 0 0 1 0-5C11 2 12 7 12 7z"/><path d="M12 7h4.5a2.5 2.5 0 0 0 0-5C13 2 12 7 12 7z"/>)SVG";
static const char IC_BEARDED_MAN[] = // Bonhomme à barbe — profil masculin
  R"SVG(<path d="M8 7.5a4 4 0 0 1 8 0"/><path d="M8 7.5c.1 2.4 1 4.1 4 5.3 3-1.5 3.9-3.8 4-6.8"/><path d="M9.8 10h4.4"/><path d="M4.5 21v-1.5A6.5 6.5 0 0 1 11 13h2a6.5 6.5 0 0 1 6.5 6.5V21"/>)SVG";
static const char IC_LONG_HAIR_WOMAN[] = // Fille aux cheveux longs — profil féminin
  R"SVG(<path d="M7 20V9.5a5 5 0 0 1 10 0V20"/><circle cx="12" cy="8" r="3.4"/><path d="M12 4.7v1.8"/><path d="M4.5 21v-1.5A6.5 6.5 0 0 1 11 13h2a6.5 6.5 0 0 1 6.5 6.5V21"/>)SVG";
static const char IC_REPEAT[] =  // Nos échanges — cycle
  R"SVG(<polyline points="17 1 21 5 17 9"/><path d="M3 11V9a4 4 0 0 1 4-4h14"/><polyline points="7 23 3 19 7 15"/><path d="M21 13v2a4 4 0 0 1-4 4H3"/>)SVG";
static const char IC_MESSAGE[] = // Messages — bulle de discussion
  R"SVG(<path d="M21 11.5a8.38 8.38 0 0 1-.9 3.8 8.5 8.5 0 0 1-7.6 4.7 8.38 8.38 0 0 1-3.8-.9L3 21l1.9-5.7a8.38 8.38 0 0 1-.9-3.8 8.5 8.5 0 0 1 4.7-7.6 8.38 8.38 0 0 1 3.8-.9h.5a8.48 8.48 0 0 1 8 8v.5z"/>)SVG";
static const char IC_SLIDERS[] = // Administration — réglages
  R"SVG(<line x1="4" y1="21" x2="4" y2="14"/><line x1="4" y1="10" x2="4" y2="3"/><line x1="12" y1="21" x2="12" y2="12"/><line x1="12" y1="8" x2="12" y2="3"/><line x1="20" y1="21" x2="20" y2="16"/><line x1="20" y1="12" x2="20" y2="3"/><line x1="1" y1="14" x2="7" y2="14"/><line x1="9" y1="8" x2="15" y2="8"/><line x1="17" y1="16" x2="23" y2="16"/>)SVG";
static const char IC_RINGS[] =   // Moments à deux — deux alliances entrelacées
  R"SVG(<circle cx="9" cy="12" r="5.2"/><circle cx="15" cy="12" r="5.2"/>)SVG";
static const char IC_LEAF[] =    // Détente et évasion — feuille
  R"SVG(<path d="M11 20A7 7 0 0 1 4 13C4 8 8 4 20 4c0 12-4 16-9 16z"/><path d="M4 13c4-1 8-5 12-9"/>)SVG";
static const char IC_FLAME[] =   // Intimité et complicité — flamme double trait
  R"SVG(<path d="M12 21c-4 0-7-2.6-7-6.5C5 10.5 8 7.5 12 3c4 4.5 7 7.5 7 11.5 0 3.9-3 6.5-7 6.5z"/><path d="M12 21c-1.8 0-3-1.3-3-3 0-1.8 1.2-3.3 3-5 1.8 1.7 3 3.2 3 5 0 1.7-1.2 3-3 3z"/>)SVG";

static String navIcon(const char* path) {
  return String(SVG_OPEN) + path + SVG_CLOSE;
}

// Icône fine associée à une catégorie (noms par défaut ; étincelle générique sinon)
String categoryIcon(const String& name) {
  if (name == "Romantisme")             return navIcon(IC_HEART);
  if (name == "Moments à deux")         return navIcon(IC_RINGS);
  if (name == "Surprises et sorties")   return navIcon(IC_GIFT);
  if (name == "Détente et évasion")     return navIcon(IC_LEAF);
  if (name == "Intimité et complicité") return navIcon(IC_FLAME);
  return navIcon(IC_SPARKLE); // Loisirs et passions + catégories personnalisées
}

// ---------------------------------------------------------------------------
// Bibliothèque de vignettes d'envies — dessins fins 24x24 sélectionnables à la
// création (Wish.icon). Teintées par la palette (stroke = currentColor) et
// rendues dans une pastille blush cerclée d'or-clair. Si aucune vignette n'est
// choisie, l'icône de la catégorie est utilisée. Le set inclut une section
// charnelle, suggestive mais jamais explicite : lèvres, cerises, plume,
// parfum, vin, main ouverte.
// ---------------------------------------------------------------------------
struct WishIcon {
  const char* id;    // identifiant court persisté dans data.json
  const char* label; // libellé affiché sous la vignette
  const char* path;  // tracé SVG (combiné avec SVG_OPEN/SVG_CLOSE)
};

static const WishIcon WISH_ICONS[] PROGMEM = {
  // Romantisme
  {"heart2",   "Deux cœurs",          R"SVG(<path transform="translate(.5,1.5) scale(.62)" d="M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z"/><path transform="translate(11.5,10.5) scale(.55)" d="M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z"/>)SVG"},
  {"letter",   "Une lettre",          R"SVG(<rect x="3" y="5.5" width="18" height="13" rx="2"/><path d="M3.5 7.5l8.5 6 8.5-6"/>)SVG"},
  {"flower",   "Une fleur",           R"SVG(<circle cx="12" cy="12" r="2.3"/><circle cx="12" cy="5.8" r="2.4"/><circle cx="17.5" cy="8.9" r="2.4"/><circle cx="17.5" cy="15.1" r="2.4"/><circle cx="12" cy="18.2" r="2.4"/><circle cx="6.5" cy="15.1" r="2.4"/><circle cx="6.5" cy="8.9" r="2.4"/>)SVG"},
  {"candle",   "Aux chandelles",      R"SVG(<path d="M12 4.5c1.6 1.8 2.4 3 2.4 4.2a2.4 2.4 0 0 1-4.8 0c0-1.2.8-2.4 2.4-4.2z"/><rect x="9.3" y="11.3" width="5.4" height="9.2" rx="1.3"/><path d="M6.5 20.5h11"/>)SVG"},
  {"rings",    "Nos alliances",       R"SVG(<circle cx="9" cy="12" r="5.2"/><circle cx="15" cy="12" r="5.2"/>)SVG"},
  // Moments à deux
  {"cups",     "Café à deux",         R"SVG(<path d="M4 10.5h7v4.5a3.5 3.5 0 0 1-7 0v-4.5z"/><path d="M13 10.5h7v4.5a3.5 3.5 0 0 1-7 0v-4.5z"/><path d="M4 12H2.6a1.7 1.7 0 0 0 0 3.4H4"/><path d="M20 12h1.4a1.7 1.7 0 0 1 0 3.4H20"/><path d="M4.5 20.5h15"/>)SVG"},
  {"dinner",   "À table",             R"SVG(<path d="M6 3v18"/><path d="M4 3v4.5a2 2 0 0 0 4 0V3"/><path d="M17.5 3c1.8 2 2.6 4.7 2.6 7.2 0 2-1.1 3.3-2.6 3.3V21"/>)SVG"},
  {"film",     "Un film",             R"SVG(<rect x="2" y="6" width="14" height="12" rx="2"/><path d="M16 10l6-3v10l-6-3"/><path d="M6.5 9.5l3 2.5-3 2.5z"/>)SVG"},
  {"moon",     "Sous la lune",        R"SVG(<path d="M21 12.8A9 9 0 1 1 11.2 3a7 7 0 0 0 9.8 9.8z"/><path d="M18 5.2l.4 1 1 .4-1 .4-.4 1-.4-1-1-.4 1-.4.4-1z"/>)SVG"},
  {"sunset",   "Coucher de soleil",   R"SVG(<path d="M5 17.5h14"/><path d="M8.2 15a3.8 3.8 0 0 1 7.6 0"/><path d="M12 6.5v2"/><path d="M5.6 9.1l1.4 1.4"/><path d="M18.4 9.1L17 10.5"/>)SVG"},
  {"picnic",   "Pique-nique",         R"SVG(<path d="M4 11h16l-1.4 7.6a2 2 0 0 1-2 1.6H7.4a2 2 0 0 1-2-1.6L4 11z"/><path d="M8 11a4 4 0 0 1 8 0"/><path d="M4 14.5h16"/>)SVG"},
  // Surprises et sorties
  {"gift",     "Un cadeau",           R"SVG(<polyline points="20 12 20 22 4 22 4 12"/><rect x="2" y="7" width="20" height="5" rx="1"/><line x1="12" y1="22" x2="12" y2="7"/><path d="M12 7H7.5a2.5 2.5 0 0 1 0-5C11 2 12 7 12 7z"/><path d="M12 7h4.5a2.5 2.5 0 0 0 0-5C13 2 12 7 12 7z"/>)SVG"},
  {"ticket",   "Une sortie",          R"SVG(<path d="M2 9a3 3 0 0 1 0 6v2a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2v-2a3 3 0 0 1 0-6V7a2 2 0 0 0-2-2H4a2 2 0 0 0-2 2z"/><path d="M13 5v2.5"/><path d="M13 11v2"/><path d="M13 16.5V19"/>)SVG"},
  {"balloon",  "Une envolée",         R"SVG(<ellipse cx="12" cy="8.6" rx="5.4" ry="5.6"/><path d="M10.9 14l1.1 1.2 1.1-1.2"/><path d="M12 15.2c-1.3 1.2-.9 2.2 0 3.2.9 1 .9 2-.4 3"/>)SVG"},
  {"mask",     "Rendez-vous mystère", R"SVG(<path d="M3.5 9.2c0-1.6 1-2.7 2.6-2.7 2 0 3.6 1.1 5.9 1.1s3.9-1.1 5.9-1.1c1.6 0 2.6 1.1 2.6 2.7 0 4-3.5 7.3-8.5 7.3s-8.5-3.3-8.5-7.3z"/><path d="M7.4 10.6c.8-.8 2.2-.8 3 0"/><path d="M13.6 10.6c.8-.8 2.2-.8 3 0"/>)SVG"},
  {"key",      "Une escapade",        R"SVG(<circle cx="7.5" cy="15.5" r="4.2"/><path d="M10.6 12.4L20.5 2.5"/><path d="M16.8 6.2l3 3"/><path d="M14.2 8.8l2 2"/>)SVG"},
  // Détente et évasion
  {"leaf",     "Au vert",             R"SVG(<path d="M11 20A7 7 0 0 1 4 13C4 8 8 4 20 4c0 12-4 16-9 16z"/><path d="M4 13c4-1 8-5 12-9"/>)SVG"},
  {"bath",     "Un bain",             R"SVG(<path d="M3 12.5h18v1.8a4.2 4.2 0 0 1-4.2 4.2H7.2A4.2 4.2 0 0 1 3 14.3v-1.8z"/><path d="M6 12.5V5.6A2.6 2.6 0 0 1 8.6 3c1.2 0 2.2.8 2.5 1.9"/><path d="M6 18.5v2"/><path d="M18 18.5v2"/>)SVG"},
  {"pillow",   "Un plaid",            R"SVG(<path d="M5.8 5.8c1.8-1.6 10.6-1.6 12.4 0 1.6 1.8 1.6 10.6 0 12.4-1.8 1.6-10.6 1.6-12.4 0-1.6-1.8-1.6-10.6 0-12.4z"/><path d="M9.5 12h5"/>)SVG"},
  {"tea",      "Une tisane",          R"SVG(<path d="M4 10h12v4.5a5 5 0 0 1-5 5H9a5 5 0 0 1-5-5V10z"/><path d="M16 11h1.6a2.7 2.7 0 0 1 0 5.4H16"/><path d="M8 6.8c0-1.1.8-1.7.8-2.8"/><path d="M11.6 6.8c0-1.1.8-1.7.8-2.8"/><path d="M4.5 20.5h11"/>)SVG"},
  {"music",    "En musique",          R"SVG(<path d="M9 18V5.5l10-2.2V15"/><circle cx="6.5" cy="18" r="2.5"/><circle cx="16.5" cy="15" r="2.5"/>)SVG"},
  // Intimité et complicité — vignettes charnelles, suggestives et élégantes
  {"lips",     "Un baiser",           R"SVG(<path d="M3 12.2c2.3-.6 4.1-3 6.1-3 1.1 0 2 .7 2.9 1.8.9-1.1 1.8-1.8 2.9-1.8 2 0 3.8 2.4 6.1 3-1.8 2.9-5.1 4.6-9 4.6s-7.2-1.7-9-4.6z"/><path d="M6.2 12.3c1.9.6 3.9.9 5.8.9s3.9-.3 5.8-.9"/>)SVG"},
  {"cherries", "Gourmandises",        R"SVG(<circle cx="8" cy="16.3" r="3.1"/><circle cx="15.6" cy="17.3" r="2.7"/><path d="M8.9 13.3C10 10.2 12.2 7.7 15.6 5.8"/><path d="M15.3 14.6c.4-3.3.5-6.2.3-8.8"/><path d="M15.6 5.8c1.6-1.6 3.7-2.1 6.2-1.6-.6 2.5-2.1 4-4.7 4.3"/>)SVG"},
  {"feather",  "Une caresse",         R"SVG(<path d="M20.24 12.24a6 6 0 0 0-8.49-8.49L5 10.5V19h8.5z"/><path d="M16 8L2 22"/><path d="M17.5 15H9"/>)SVG"},
  {"perfume",  "Un parfum",           R"SVG(<rect x="7.8" y="9.2" width="8.4" height="11.6" rx="2.6"/><path d="M10.3 9.2V6.8h3.4v2.4"/><rect x="9.8" y="3.6" width="4.4" height="3.2" rx="1.2"/><path d="M15.8 5.2h3"/><path d="M18.8 3.7v3"/>)SVG"},
  {"wine",     "Un vin partagé",      R"SVG(<path d="M7.5 3h9l-.6 5.6a3.9 3.9 0 0 1-7.8 0L7.5 3z"/><path d="M12 12.5V20"/><path d="M8.5 20.5h7"/><path d="M8.1 7.3h7.8"/>)SVG"},
  {"hands",    "Dans tes mains",      R"SVG(<path d="M18 11V6a2 2 0 0 0-2-2a2 2 0 0 0-2 2"/><path d="M14 10V4a2 2 0 0 0-2-2a2 2 0 0 0-2 2v2"/><path d="M10 10.5V6a2 2 0 0 0-2-2a2 2 0 0 0-2 2v8"/><path d="M18 8a2 2 0 1 1 4 0v6a8 8 0 0 1-8 8h-2c-2.8 0-4.5-.86-5.99-2.34l-3.6-3.6a2 2 0 0 1 2.83-2.82L7 15"/>)SVG"},
  {"hug",        "Un enlacement",       R"SVG(<circle cx="9" cy="5.2" r="2.1"/><circle cx="15" cy="5.2" r="2.1"/><path d="M5.2 21c0-5.2 1.6-8.8 3.8-8.8 1.6 0 2.7 1.5 3.1 3.9"/><path d="M18.8 21c0-5.2-1.6-8.8-3.8-8.8-1.6 0-2.7 1.5-3.1 3.9"/><path d="M9.5 12.9c1.6 1.1 3.4 1.1 5 0"/>)SVG"},
  {"spoon",      "La cuillère",         R"SVG(<circle cx="5" cy="7.5" r="1.9"/><circle cx="8.6" cy="5.8" r="1.9"/><path d="M4 9.6c-1.7 3.8-1.4 7.5 1 10.4"/><path d="M9.2 8c-2.5 3.1-2.7 6.8-1 10.8"/><path d="M3.5 21.8c5.6.7 11.3.6 17-.6"/>)SVG"},
  {"intertwined","Entremêlés",          R"SVG(<path d="M5.5 18.8c3 1.7 5.5.2 5.5-3 0-2.9 2.6-4.9 5.6-3.6"/><path d="M18.5 18.8c-3 1.7-5.5.2-5.5-3 0-2.9-2.6-4.9-5.6-3.6"/>)SVG"},
  {"facing",     "Face à face",         R"SVG(<circle cx="7.2" cy="6.4" r="2"/><circle cx="16.8" cy="6.4" r="2"/><path d="M6.2 20.8c-.7-4.8 0-8.2 1-10"/><path d="M17.8 20.8c.7-4.8 0-8.2-1-10"/><path d="M8.2 20.8c1.5-2.6 4.7-3.4 7.8-2.6"/><path d="M15.8 20.8c-1.5-2.6-4.7-3.4-7.8-2.6"/>)SVG"},
};

int wishIconCount() { return sizeof(WISH_ICONS) / sizeof(WISH_ICONS[0]); }

String wishIconId(int index) {
  if (index < 0 || index >= wishIconCount()) return "";
  return String(WISH_ICONS[index].id);
}

String wishIconLabel(int index) {
  if (index < 0 || index >= wishIconCount()) return "";
  return String(WISH_ICONS[index].label);
}

String wishIconSvg(int index) {
  if (index < 0 || index >= wishIconCount()) return "";
  return navIcon(WISH_ICONS[index].path);
}

// Vignette rendue pour une envie : celle choisie, sinon l'icône de catégorie
String wishIcon(const String& id, const String& category) {
  for (int i = 0; i < wishIconCount(); i++) {
    if (id == WISH_ICONS[i].id) return navIcon(WISH_ICONS[i].path);
  }
  return categoryIcon(category);
}

// N'accepte que les identifiants de la bibliothèque (garde côté serveur)
String sanitizeWishIcon(const String& id) {
  for (int i = 0; i < wishIconCount(); i++) {
    if (id == WISH_ICONS[i].id) return id;
  }
  return "";
}

// En-tête de carte d'envie : pastille vignette + titre
String wishHead(const Wish& w) {
  return String("<div class=\"wish-head\"><span class=\"wish-ico\">") + wishIcon(w.icon, w.category) +
         "</span><h3 class=\"wish-title\">" + esc(w.title) + "</h3></div>\n";
}

// Ligne compacte des listes : seuls la vignette, le titre, les points et
// l'accès au détail restent visibles.
String wishListItem(const Wish& w) {
  return String("<li class=\"wish-list-item\">\n<span class=\"wish-ico\">") +
         wishIcon(w.icon, w.category) + "</span>\n" +
         "<h3 class=\"wish-list-title\">" + esc(w.title) + "</h3>\n" +
         pointsBadge(w.points) +
         "<a class=\"btn-secondary btn-sm wish-detail-btn\" href=\"/wishes/" + esc(w.id) +
         "\">Voir le détail</a>\n</li>\n";
}

struct NavItem {
  const char* path;
  const char* iconPath; // path SVG de l'icône (combiné avec SVG_OPEN/CLOSE)
  const char* label;
  const char* rubrique; // badge de notifications (nullptr = aucun)
};

String renderPage(const String& title, const String& currentPath, const String& userId,
                  const String& userDisplayName, bool isAdmin, const String& bodyHtml) {
  const bool aliceConnected = (userId == "Alice");
  const char* myWishesIcon = aliceConnected ? IC_LONG_HAIR_WOMAN : IC_BEARDED_MAN;
  const char* partnerWishesIcon = aliceConnected ? IC_BEARDED_MAN : IC_LONG_HAIR_WOMAN;
  const NavItem NAV[] = {
    {"/dashboard",      IC_HEART,          "Accueil",      nullptr},
    {"/my-wishes",      myWishesIcon,      "Mes envies",   nullptr},
    {"/partner-wishes", partnerWishesIcon, "Ses envies",   RUBRIQUE_PARTNER},
    {"/exchanges",      IC_REPEAT,         "Échanges",     RUBRIQUE_EXCHANGES},
    {"/messages",       IC_MESSAGE,        "Messages",     RUBRIQUE_MESSAGES},
  };
  const int NAV_N = sizeof(NAV) / sizeof(NAV[0]);

  String html;
  html.reserve(bodyHtml.length() + 6144);
  html += "<!DOCTYPE html>\n<html lang=\"fr\">\n<head>\n<meta charset=\"UTF-8\"/>\n<title>";
  html += esc(title);
  html += " - Love Market</title>\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"/>\n";
  html += "<link rel=\"icon\" type=\"image/svg+xml\" href=\"/favicon.svg\"/>\n";
  html += "<link rel=\"stylesheet\" href=\"/style.css\"/>\n</head>\n<body>\n";

  // --- Topbar : logo + administration (invisible pour Alice) ---
  html += "<header class=\"topbar\">\n<div class=\"logo\">" + navIcon(IC_HEART) + "Love Market</div>\n";
  html += "<div class=\"user-info\">\n";
  if (isAdmin) {
    html += "<a href=\"/admin\" class=\"admin-link\" title=\"Administration\">" + navIcon(IC_SLIDERS) + "</a>\n";
  }
  html += "<a href=\"/logout\" class=\"logout\">" + esc(userDisplayName) + " · Déconnexion</a>\n";
  html += "</div>\n</header>\n";

  // --- Contenu ---
  html += "<main class=\"page" + String(currentPath == "/messages" ? " page-messages" : "") + "\">\n" + bodyHtml + "\n</main>\n";

  // --- Navigation basse ---
  html += "<nav class=\"bottomnav\">\n";
  for (int i = 0; i < NAV_N; i++) {
    const NavItem& item = NAV[i];
    html += "<a href=\"" + String(item.path) + "\" class=\"" + navClass(currentPath, item.path) + "\">\n";
    html += "<span class=\"ico\">" + navIcon(item.iconPath) + "</span>\n";
    html += "<span class=\"lbl\">" + String(item.label) + "</span>\n";
    if (item.rubrique) {
      // Messagerie : les non-lus vivent dans Message.hasReadAt, pas Notification.
      int badge = (String(item.rubrique) == RUBRIQUE_MESSAGES)
                      ? countUnreadMessages(userId)
                      : countUnreadForRubrique(userId, item.rubrique);
      if (badge > 0) {
        html += "<span class=\"nav-badge\">" + String(badge) + "</span>\n";
      }
    }
    html += "</a>\n";
  }
  html += "</nav>\n</body>\n</html>";
  return html;
}

String renderBarePage(const String& headHtml, const String& bodyHtml) {
  String html;
  html.reserve(bodyHtml.length() + 1024);
  html += "<!DOCTYPE html>\n<html lang=\"fr\">\n<head>\n<meta charset=\"UTF-8\"/>\n"
          "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"/>\n"
          "<link rel=\"icon\" type=\"image/svg+xml\" href=\"/favicon.svg\"/>\n";
  html += headHtml;
  html += "</head>\n<body>\n" + bodyHtml + "\n</body>\n</html>";
  return html;
}

// ---------------------------------------------------------------------------
// CSS complet — palette glamour : ivoire rosé, prune profond, or vieilli.
// Typographie serif pour les titres, boutons pill, filets dorés discrets.
// Mobile-first, embarqué en PROGMEM.
// ---------------------------------------------------------------------------
const char LM_STYLE_CSS[] PROGMEM = R"CSSRAW(
:root {
  --fond: #fdf9f7;           /* ivoire rosé */
  --blush: #f7e7eb;          /* rose poudré */
  --plum: #6d2438;           /* prune profond — titres, actions */
  --plum-clair: #8b3450;
  --or: #b08d57;             /* or vieilli — accents */
  --or-clair: #d9c193;       /* filets dorés */
  --creme: #fbf4e8;          /* crème dorée — fonds de sélection */
  --texte: #463840;
  --gris: #99888f;
  --card: #fffefc;
  --ligne: #eddfdf;
}
* { box-sizing: border-box; }
body {
  margin: 0;
  font-family: system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif;
  background: var(--fond);
  color: var(--texte);
  font-size: 16px;
  line-height: 1.5;
}
h1, h2, h3 { font-family: Georgia, 'Times New Roman', serif; color: var(--plum); font-weight: 600; letter-spacing: .015em; }
a { color: var(--plum); text-decoration: none; }
a:hover { text-decoration: underline; }

/* --- Topbar : prune profond, filet doré, logo en trait fin --- */
.topbar {
  display: flex; align-items: center; justify-content: space-between; gap: 8px;
  padding: 11px 14px;
  background: linear-gradient(135deg, var(--plum) 0%, #904763 100%);
  border-bottom: 1px solid rgba(217, 193, 147, .65);
  color: #fff; position: sticky; top: 0; z-index: 20;
}
.logo {
  display: inline-flex; align-items: center; gap: 7px;
  font-family: Georgia, serif; font-weight: 700; font-size: 1.15rem; letter-spacing: .06em;
}
.logo svg { width: 17px; height: 17px; stroke: #e8d2a4; }
.user-info { display: flex; align-items: center; gap: 8px; }
.admin-link { color: #fff; }
.admin-link svg { width: 18px; height: 18px; display: block; }
.logout {
  color: #fff; font-size: .78rem; padding: 4px 10px; border-radius: 999px;
  background: rgba(255, 255, 255, .14);
}

/* --- Navigation basse mobile : icônes SVG fines, actif marqué d'un filet or --- */
.bottomnav {
  position: fixed; bottom: 0; left: 0; right: 0; z-index: 30;
  display: flex; background: var(--card); border-top: 1px solid var(--ligne);
  box-shadow: 0 -4px 16px rgba(109, 36, 56, .07);
  padding-bottom: env(safe-area-inset-bottom, 0px);
}
.bottomnav a {
  flex: 1; display: flex; flex-direction: column; align-items: center; justify-content: center;
  gap: 3px; padding: 7px 2px 9px; min-height: 46px;
  font-size: .66rem; color: var(--gris); text-decoration: none; position: relative;
}
.bottomnav a .ico { display: flex; }
.bottomnav a .ico svg { width: 21px; height: 21px; display: block; }
.bottomnav a.nav-active { color: var(--plum); font-weight: 600; }
.bottomnav a.nav-active::before {
  content: ""; position: absolute; top: 0; left: 24%; right: 24%; height: 2px;
  background: var(--or); border-radius: 0 0 3px 3px;
}
.nav-badge {
  position: absolute; top: 2px; right: calc(50% - 27px);
  background: var(--plum); color: #fff;
  font-size: .7rem; font-weight: 700; border-radius: 999px;
  min-width: 19px; height: 19px; padding: 0 5px;
  display: flex; align-items: center; justify-content: center;
  border: 2px solid var(--or-clair);
  box-shadow: 0 1px 5px rgba(109, 36, 56, .45);
  animation: nav-pulse 1.8s ease-in-out infinite;
}
/* L'oeil est attire par le mouvement : une pulsation douce rend la pastille
   visible de loin, meme au coin de l'oeil, sans crier sur le design. */
@keyframes nav-pulse {
  0%, 100% { transform: scale(1); }
  50% { transform: scale(1.22); }
}
@media (min-width: 720px) {
  .bottomnav { max-width: 720px; left: 50%; transform: translateX(-50%); border-radius: 18px 18px 0 0; }
  .bottomnav a { font-size: .72rem; }
}

/* --- Messagerie du couple : un fil unique, deux voix --- */
.msg-thread { display: flex; flex-direction: column; gap: 10px; margin-bottom: 14px; }
.msg-row { display: flex; }
.msg-row.msg-me { justify-content: flex-end; }
.msg-row.msg-them { justify-content: flex-start; }
.msg-bubble {
  max-width: 78%; padding: 9px 13px; border-radius: 16px;
  font-size: .95rem; line-height: 1.45; white-space: pre-wrap;
  box-shadow: 0 2px 8px rgba(109, 36, 56, .08);
}
.msg-me .msg-bubble { background: var(--plum); color: #fff; border-bottom-right-radius: 5px; }
.msg-them .msg-bubble { background: var(--blush); color: var(--texte); border-bottom-left-radius: 5px; }
.msg-time { font-size: .68rem; opacity: .55; margin-top: 3px; text-align: right; }
.msg-form {
  position: fixed; z-index: 25; left: 50%; bottom: calc(60px + env(safe-area-inset-bottom, 0px));
  transform: translateX(-50%); width: calc(100% - 24px); max-width: 648px;
  background: var(--card); border: 1px solid var(--ligne); border-radius: 14px; padding: 12px 14px;
  box-shadow: 0 -4px 20px rgba(109, 36, 56, .10);
  display: flex; gap: 10px; align-items: flex-end;
}
.msg-form textarea { flex: 1; min-height: 44px; max-height: 120px; margin-top: 0; }
.msg-form .btn-primary { margin: 0; white-space: nowrap; }
.bottomnav a .lbl { white-space: nowrap; }

/* --- Contenu --- */
.page { max-width: 680px; margin: 0 auto; padding: 18px 16px 92px; }
.page-messages { padding-bottom: calc(230px + env(safe-area-inset-bottom, 0px)); }
.section { margin-bottom: 24px; }
.section-title { margin: 0 0 6px; font-size: 1.5rem; }
.section-title::after {
  content: ""; display: block; width: 38px; height: 1px;
  background: var(--or-clair); margin-top: 7px;
}
.subtitle { margin: 0 0 14px; color: var(--gris); font-size: .92rem; }
.card {
  background: var(--card); border: 1px solid var(--ligne); border-radius: 16px;
  padding: 16px 18px; margin-bottom: 14px;
  box-shadow: 0 4px 16px rgba(109, 36, 56, .05);
}
.wish-card { animation: fadein .35s ease-out both; }
@keyframes fadein {
  from { opacity: 0; transform: translateY(6px); }
  to { opacity: 1; transform: none; }
}
.wish-title { margin: 0 0 6px; font-size: 1.12rem; }
.detail-title { margin: 18px 0 2px; font-size: 1.05rem; }
.wish-desc { margin: 6px 0; white-space: pre-line; }
.wish-meta {
  display: flex; flex-wrap: wrap; gap: 6px; align-items: center;
  margin: 8px 0; font-size: .78rem; color: var(--gris);
}
.wish-list { list-style: none; margin: 0; padding: 0; display: grid; gap: 10px; }
.wish-list-item {
  display: grid; grid-template-columns: auto minmax(0, 1fr) auto auto;
  align-items: center; gap: 10px 12px;
  background: var(--card); border: 1px solid var(--ligne); border-radius: 14px;
  padding: 11px 12px; box-shadow: 0 3px 12px rgba(109, 36, 56, .04);
}
.wish-list-title { margin: 0; font-size: 1rem; overflow-wrap: anywhere; }
.wish-detail-btn { white-space: nowrap; }
@media (max-width: 480px) {
  .wish-list-item { grid-template-columns: auto minmax(0, 1fr) auto; }
  .wish-detail-btn { grid-column: 2 / -1; justify-self: start; }
}
.chip {
  border: 1px solid var(--ligne); color: var(--gris);
  border-radius: 999px; padding: 2px 10px; font-size: .73rem; letter-spacing: .02em;
}
.points-badge {
  display: inline-block; background: var(--creme); color: var(--plum);
  border: 1px solid var(--or-clair); border-radius: 999px;
  padding: 3px 10px; font-size: .76rem; font-weight: 600; white-space: nowrap;
}
.status { border-radius: 999px; padding: 2px 10px; font-size: .73rem; letter-spacing: .02em; }
.status-open { border: 1px solid var(--ligne); color: var(--gris); }
.status-accepted { background: var(--blush); color: var(--plum); }
.status-completed { background: #e7efe6; color: #4f6b52; }
.status-cancelled { border: 1px solid var(--ligne); color: var(--gris); }
.empty {
  border: 1px dashed var(--ligne); border-radius: 16px; padding: 20px 18px;
  text-align: center; color: var(--gris);
  font-family: Georgia, serif; font-style: italic; font-size: .95rem;
}
.actions { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 12px; }

/* --- Boutons : pill, capitales espacées, prune et or --- */
button { font-family: inherit; }
.btn-primary, .btn-secondary, .btn-danger {
  display: inline-block; border-radius: 999px; border: none; cursor: pointer;
  padding: 12px 22px; min-height: 44px;
  font-size: .82rem; font-weight: 600; letter-spacing: .09em; text-transform: uppercase;
  text-align: center; transition: transform .15s ease, box-shadow .15s ease, background .15s ease;
}
.btn-primary {
  background: var(--plum); color: #fff;
  box-shadow: 0 4px 14px rgba(109, 36, 56, .28);
}
.btn-primary:hover { background: var(--plum-clair); transform: translateY(-1px); }
.btn-secondary {
  background: transparent; color: var(--plum); border: 1px solid var(--or-clair);
}
.btn-secondary:hover { background: var(--creme); }
.btn-danger {
  background: transparent; color: #9c3d3d; border: 1px solid #dfb0b0;
}
.btn-danger:hover { background: #fbf0f0; }
.btn-full { display: block; width: 100%; }
@media (max-width: 600px) {
  .card .btn-primary, .card .btn-secondary, .card .btn-danger { display: block; width: 100%; }
}

/* --- Formulaires : focus doré --- */
.form label { display: block; font-size: .9rem; margin-bottom: 12px; color: var(--gris); }
.form-block { display: block; font-size: .9rem; margin-bottom: 12px; color: var(--gris); }
.label-text { display: block; }
input, textarea, select {
  width: 100%; padding: 10px 12px; border-radius: 10px; border: 1px solid var(--ligne);
  margin-top: 4px; font-family: inherit; font-size: 1rem; background: #fff; color: var(--texte);
}
textarea { resize: vertical; }
input:focus, textarea:focus, select:focus {
  outline: none; border-color: var(--or-clair);
  box-shadow: 0 0 0 3px rgba(217, 193, 147, .3);
}
.points-control { display: flex; align-items: center; gap: 12px; margin-top: 8px; }
.points-control input[type="range"] { flex: 1; accent-color: var(--plum); padding: 0; border: 0; box-shadow: none; }
.points-control output {
  flex: 0 0 auto; min-width: 74px; text-align: center; padding: 7px 10px;
  border-radius: 999px; background: var(--creme); border: 1px solid var(--or-clair);
  color: var(--plum); font-weight: 600;
}

/* --- Messages --- */
.error {
  background: #fbeeec; color: #9c3d3d; padding: 10px 12px;
  border-radius: 10px; margin-bottom: 12px; border-left: 4px solid #c86b6b;
}
.success {
  background: #e6f2e7; color: #4a6b50; padding: 10px 12px;
  border-radius: 10px; margin-bottom: 12px; border-left: 4px solid #7aa883;
}
.success-recap { animation: recap-in .45s ease-out both; }
.hint { margin-top: 12px; font-size: .85rem; color: var(--gris); }

/* --- Connexion : monogrammes serif cerclés d'or --- */
.center-card { display: flex; justify-content: center; align-items: center; min-height: 82vh; padding: 16px; }
.card-login { max-width: 420px; width: 100%; }
.title { margin: 0 0 6px; text-align: center; font-size: 1.7rem; }
.user-select { display: flex; gap: 12px; margin: 14px 0 16px; }
.user-btn {
  flex: 1; display: flex; flex-direction: column; align-items: center; gap: 8px;
  padding: 18px 10px 14px;
  border: 1px solid var(--ligne); border-radius: 16px; background: var(--card);
  color: var(--texte); cursor: pointer;
  transition: border-color .2s, background .2s, box-shadow .2s;
}
.user-mono {
  width: 46px; height: 46px; border-radius: 50%;
  display: flex; align-items: center; justify-content: center;
  border: 1px solid var(--or-clair); background: var(--creme);
  color: var(--plum);
  font-family: Georgia, serif; font-size: 1.35rem;
}
.user-name { font-size: .88rem; letter-spacing: .04em; color: var(--gris); }
.user-btn:hover { border-color: var(--or-clair); }
.user-btn.selected { border-color: var(--or); background: var(--blush); box-shadow: 0 4px 14px rgba(109, 36, 56, .12); }
.user-btn.selected .user-mono { background: var(--plum); border-color: var(--plum); color: #fff; }
.user-btn.selected .user-name { color: var(--plum); font-weight: 600; }

/* --- Accueil --- */
.home-hero { text-align: center; margin: 12px 0 22px; }
.home-hero h1 { margin: 0 0 8px; font-size: 1.9rem; }
.home-hero h1::after {
  content: ""; display: block; width: 54px; height: 1px;
  background: var(--or); margin: 10px auto 0;
}
.home-hero p { margin: 0 0 18px; color: var(--gris); }
.mini-list { display: grid; gap: 10px; }
@media (min-width: 640px) { .mini-list { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
.mini-card {
  background: var(--card); border: 1px solid var(--ligne); border-radius: 14px;
  padding: 12px 14px; font-size: .92rem; transition: border-color .2s;
}
.mini-card:hover { border-color: var(--or-clair); text-decoration: none; }
.mini-card .m-title { font-weight: 600; color: var(--plum); }
.footer-quiet {
  text-align: center; color: var(--gris); font-size: .8rem; margin-top: 18px;
  letter-spacing: .02em;
}
.progress {
  background: var(--blush); border-radius: 999px; height: 10px; overflow: hidden; margin: 8px 0;
}
.progress-fill {
  background: linear-gradient(90deg, var(--or-clair), var(--plum));
  height: 100%; border-radius: 999px;
  transition: width .45s ease;
}

/* --- Trois jauges coopératives --- */
.gauges { padding: 16px 18px; margin-bottom: 20px; }
.gauges-heading { display: flex; justify-content: space-between; align-items: baseline; margin-bottom: 14px; }
.gauges-heading span { font-family: Georgia, serif; color: var(--plum); font-size: 1.12rem; font-weight: 600; }
.gauges-heading small { color: var(--gris); font-size: .7rem; text-transform: uppercase; letter-spacing: .1em; }
.gauge-row + .gauge-row { margin-top: 13px; }
.gauge-label { display: flex; justify-content: space-between; gap: 12px; font-size: .86rem; margin-bottom: 5px; }
.gauge-label strong { color: var(--plum); font-variant-numeric: tabular-nums; }
.gauge-row small { display: block; margin-top: 4px; color: var(--gris); font-size: .7rem; }
.gauge-progress { height: 8px; margin: 0; }
.gauge-couple .progress-fill { background: linear-gradient(90deg, var(--or-clair), var(--plum)); }
.gauge-him .progress-fill { background: linear-gradient(90deg, #d9c193, #8b3450); }
.gauge-her .progress-fill { background: linear-gradient(90deg, #efc3ce, #b65f7c); }

/* --- Récapitulatif et historique --- */
.recap {
  display: flex; flex-wrap: wrap; gap: 7px; margin: 10px 0 4px;
  animation: recap-in .45s ease-out both;
}
.recap span { background: var(--creme); border: 1px solid var(--or-clair); border-radius: 999px; padding: 4px 9px; color: var(--plum); font-size: .78rem; font-weight: 600; }
@keyframes recap-in { from { opacity: 0; transform: translateY(5px) scale(.98); } to { opacity: 1; transform: none; } }
.history-movements { display: flex; flex-wrap: wrap; gap: 6px; margin: 8px 0; }
.history-movements span { border-radius: 999px; padding: 3px 8px; background: var(--blush); color: var(--plum); font-size: .74rem; }
.legacy-note { color: var(--gris); font-size: .78rem; font-style: italic; }
.table-wrap { overflow-x: auto; }

/* --- Admin --- */
.table { width: 100%; border-collapse: collapse; font-size: .85rem; }
.table th, .table td { border-bottom: 1px solid var(--ligne); padding: 7px 6px; text-align: left; }
.table th {
  background: var(--creme); color: var(--plum);
  text-transform: uppercase; font-size: .68rem; letter-spacing: .08em;
}
.inline-form { display: inline-block; }
.inline-form input, .inline-form select { width: auto; margin: 0; }

/* --- Nouveautés, vedette, inspiration, moments --- */
.since-banner {
  background: var(--blush); border: 1px solid var(--or-clair); border-radius: 14px;
  padding: 12px 16px; margin-bottom: 18px; font-size: .88rem; color: var(--plum);
}
.vedette {
  background: var(--creme); border: 1px solid var(--or-clair); border-radius: 16px;
  padding: 16px 18px; margin: 6px 0 22px;
}
.vedette-label {
  display: block; font-size: .66rem; text-transform: uppercase; letter-spacing: .14em;
  color: var(--or); font-weight: 600; margin-bottom: 6px;
}
.vedette-title { margin: 0 0 8px; font-size: 1.18rem; }
.idea-cat {
  display: block; font-size: .64rem; text-transform: uppercase; letter-spacing: .12em;
  color: var(--or); font-weight: 600; margin-bottom: 4px;
}
.idea-title {
  font-family: Georgia, serif; font-size: .98rem; color: var(--plum);
  display: block; margin-bottom: 10px;
}
.btn-sm { padding: 7px 16px; min-height: 34px; font-size: .72rem; }
.moment-card { border-color: var(--or-clair); }
.moment-head { display: flex; align-items: center; gap: 8px; margin-bottom: 4px; }
.moment-head svg { width: 18px; height: 18px; stroke: var(--or); }
.m-cat {
  font-size: .64rem; text-transform: uppercase; letter-spacing: .12em;
  color: var(--or); font-weight: 600;
}
.moment-quote {
  margin: 10px 0; font-family: Georgia, serif; font-style: italic;
  font-size: 1.08rem; color: var(--plum); line-height: 1.45;
}
.form label.check { display: flex; align-items: flex-start; gap: 8px; color: var(--texte); }
.form label.check input { width: auto; margin: 2px 0 0; }

/* --- Vignettes d'envies : pastille blush + sélecteur graphique --- */
.wish-head { display: flex; align-items: center; gap: 11px; margin-bottom: 5px; }
.wish-head .wish-title, .wish-head .vedette-title { margin: 0; }
.wish-ico {
  flex: 0 0 auto; width: 42px; height: 42px; border-radius: 50%;
  display: flex; align-items: center; justify-content: center;
  background: var(--blush); border: 1px solid var(--or-clair);
}
.wish-ico svg { width: 22px; height: 22px; stroke: var(--plum); }
.icon-pick { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 6px; }
.icon-pick label { margin: 0; display: block; }
.icon-pick input { position: absolute; opacity: 0; width: 1px; height: 1px; margin: 0; }
.ipick-box {
  display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 3px;
  width: 76px; height: 66px; border: 1px solid var(--ligne); border-radius: 12px;
  background: var(--card); cursor: pointer; transition: border-color .15s, background .15s;
}
.ipick-box svg { width: 25px; height: 25px; stroke: var(--plum); }
.ipick-name {
  font-size: .56rem; letter-spacing: .02em; color: var(--gris);
  text-align: center; line-height: 1.15; padding: 0 3px;
}
.icon-pick label:has(input:checked) .ipick-box {
  border-color: var(--or); background: var(--creme);
  box-shadow: 0 3px 10px rgba(109, 36, 56, .10);
}
.icon-pick label:has(input:checked) .ipick-name { color: var(--plum); font-weight: 600; }

/* --- Fond décoratif discret --- */
.page::before {
  content: "\2766"; position: fixed; right: 4%; top: 16%;
  font-size: 64px; opacity: .07; color: var(--or-clair);
  pointer-events: none;
}
)CSSRAW";

// ---------------------------------------------------------------------------
// Favicon — cœur en trait doré sur cercle blush
// ---------------------------------------------------------------------------
const char LM_FAVICON_SVG[] PROGMEM =
  "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 100 100\">\n"
  "  <circle cx=\"50\" cy=\"50\" r=\"50\" fill=\"#f7e7eb\"/>\n"
  "  <path transform=\"translate(16,17) scale(2.8)\" d=\"M20.84 4.61a5.5 5.5 0 0 0-7.78 0L12 5.67l-1.06-1.06a5.5 5.5 0 0 0-7.78 7.78l1.06 1.06L12 21.23l7.78-7.78 1.06-1.06a5.5 5.5 0 0 0 0-7.78z\" fill=\"none\" stroke=\"#b08d57\" stroke-width=\"1.5\" stroke-linejoin=\"round\"/>\n"
  "</svg>\n";
