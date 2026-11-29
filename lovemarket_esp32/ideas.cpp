#include "ideas.h"

// ---------------------------------------------------------------------------
// Banque d'inspiration locale — 48 idées réparties sur les catégories par
// défaut. Embarquée en flash, aucun réseau ni stockage requis. Le formulaire
// de création pré-remplit titre et catégorie via /wishes/new?idea=N.
// ---------------------------------------------------------------------------
struct Idea {
  const char* title;
  const char* category;
};

static const Idea IDEAS[] PROGMEM = {
  // Romantisme
  {"Recréer notre premier rendez-vous",                  "Romantisme"},
  {"Dîner aux chandelles improvisé à la maison",         "Romantisme"},
  {"Une lettre à la main, à relire quand tu veux",       "Romantisme"},
  {"Petit-déjeuner au lit un matin de semaine",          "Romantisme"},
  {"Une playlist faite pour moi, avec nos chansons",     "Romantisme"},
  {"Danse lente dans le salon, lumière tamisée",         "Romantisme"},
  {"Un mot doux caché dans mon sac ou ma poche",         "Romantisme"},
  {"M'écrire ce que tu as aimé de notre semaine",        "Romantisme"},
  // Moments à deux
  {"Une soirée sans téléphones, juste nous",             "Moments à deux"},
  {"Cuisiner ensemble un plat qu'on ne connaît pas",     "Moments à deux"},
  {"Un pique-nique au coucher du soleil",                "Moments à deux"},
  {"Une soirée jeux ou puzzle, chocolat chaud",          "Moments à deux"},
  {"Se lever tôt pour un café et le lever du soleil",    "Moments à deux"},
  {"Une promenade sans but, main dans la main",          "Moments à deux"},
  {"Un dimanche entier réservé pour nous deux",          "Moments à deux"},
  {"Faire un album papier de nos moments",               "Moments à deux"},
  // Surprises et sorties
  {"Un rendez-vous mystère, tu prépares tout",           "Surprises et sorties"},
  {"Une sortie cinéma, film de mon choix",               "Surprises et sorties"},
  {"Une escapade d'une nuit, valise prête",              "Surprises et sorties"},
  {"Des fleurs sans raison particulière",                "Surprises et sorties"},
  {"Un petit cadeau glissé dans mon sac",                "Surprises et sorties"},
  {"M'emmener admirer un coucher de soleil",             "Surprises et sorties"},
  {"Une expo, un concert ou un marché à découvrir",      "Surprises et sorties"},
  {"Une chasse au trésor organisée à la maison",         "Surprises et sorties"},
  // Détente et évasion
  {"Un massage relaxant à la maison",                    "Détente et évasion"},
  {"Une journée pyjama et série, sans culpabilité",      "Détente et évasion"},
  {"Tu gères tout le ménage pendant que je respire",    "Détente et évasion"},
  {"Un bain moussant préparé, bougies et musique",       "Détente et évasion"},
  {"Un brunch au lit un dimanche pluvieux",              "Détente et évasion"},
  {"Une sieste tranquille, réveil en douceur",           "Détente et évasion"},
  {"Une balade en forêt ou au bord de l'eau",            "Détente et évasion"},
  {"Un moment lecture côte à côte, silence complice",    "Détente et évasion"},
  // Intimité et complicité
  {"Une soirée câlins et films doux",                    "Intimité et complicité"},
  {"Me chuchoter ce que tu aimes chez moi",              "Intimité et complicité"},
  {"Une soirée questions osées à deux",                  "Intimité et complicité"},
  {"Masser mes épaules après une longue journée",        "Intimité et complicité"},
  {"Un baiser surprise à un moment inattendu",           "Intimité et complicité"},
  {"Partager une envie que tu n'as jamais osé dire",     "Intimité et complicité"},
  {"Une soirée sensualité : parfum, musique, lenteur",   "Intimité et complicité"},
  {"Un câlin de dix minutes sans parler",                "Intimité et complicité"},
  // Loisirs et passions
  {"M'apprendre quelque chose que tu maîtrises",         "Loisirs et passions"},
  {"Participer à mon hobby préféré, sans râler",         "Loisirs et passions"},
  {"Un atelier créatif à deux : poterie, peinture",      "Loisirs et passions"},
  {"Me supporter pendant un marathon de série",          "Loisirs et passions"},
  {"Une activité sportive essayée ensemble",             "Loisirs et passions"},
  {"Une sortie culturelle choisie pour moi",             "Loisirs et passions"},
  {"Monter un petit projet à deux, de A à Z",            "Loisirs et passions"},
  {"Une séance photo maison, moi en vedette",            "Loisirs et passions"},
};

int ideasCount() { return sizeof(IDEAS) / sizeof(IDEAS[0]); }

String ideaTitle(int index) {
  if (index < 0 || index >= ideasCount()) return "";
  return String(IDEAS[index].title);
}

String ideaCategory(int index) {
  if (index < 0 || index >= ideasCount()) return "";
  return String(IDEAS[index].category);
}
