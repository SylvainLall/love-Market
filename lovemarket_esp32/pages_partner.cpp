#include "pages.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// Helpers locaux
// ---------------------------------------------------------------------------
static String chipCategory(const Wish& w) {
  return w.category.isEmpty() ? String("") : String("<span class=\"chip\">") + esc(w.category) + "</span>";
}

static String chipDate(const Wish& w) {
  return w.desiredDate.isEmpty() ? String("") : String("<span class=\"chip\">") + esc(w.desiredDate) + "</span>";
}

static String statusChip(const Wish& w) {
  if (w.status == "open") return "<span class=\"status status-open\">disponible</span>";
  if (w.status == "accepted") return "<span class=\"status status-accepted\">en cours</span>";
  if (w.status == "completed") return "<span class=\"status status-completed\">réalisée</span>";
  return "<span class=\"status status-cancelled\">annulée</span>";
}

static String signedNumber(int value) {
  return (value >= 0 ? String("+") : String("")) + String(value);
}

static String movementHtml(const GaugeMovement& m) {
  String s = "<div class=\"history-movements\">";
  s += "<span>Lui " + signedNumber(m.himDelta) + "</span>";
  s += "<span>Elle " + signedNumber(m.herDelta) + "</span>";
  s += "<span>Couple " + signedNumber(m.coupleDelta) + "</span></div>\n";
  return s;
}

static String exchangePreview(const Wish& w) {
  User* maker = findUser(w.acceptedBy);
  User* author = findUser(w.userId);
  if (!maker || !author || (maker->id == "Sylvain") == (author->id == "Sylvain")) return "";
  bool makerIsSylvain = maker->id == "Sylvain";
  int makerGauge = makerIsSylvain ? g_gauges.him : g_gauges.her;
  int authorGauge = author->id == "Sylvain" ? g_gauges.him : g_gauges.her;
  int exchanged = min(w.points, min(authorGauge, 100 - makerGauge));
  if (exchanged < 0) exchanged = 0;
  GaugeMovement m;
  m.requestedPoints = w.points;
  m.exchangedPoints = exchanged;
  m.himDelta = makerIsSylvain ? exchanged : -exchanged;
  m.herDelta = makerIsSylvain ? -exchanged : exchanged;
  m.coupleMultiplier = g_gaugeSettings.coupleMultiplier;
  m.coupleDelta = coupleGainForPoints(exchanged);
  String s = "<p class=\"hint\">À la validation : " + String(m.exchangedPoints) +
             (m.exchangedPoints == 1 ? " point échangé" : " points échangés") + ".</p>\n";
  s += movementHtml(m);
  return s;
}

// ---------------------------------------------------------------------------
// GET /partner-wishes — découverte des envies du partenaire
// ---------------------------------------------------------------------------
String pagePartnerWishes(User& user) {
  User* partner = findPartnerOf(user.id);
  String pName = partner ? partner->displayName : String("ton partenaire");
  String b;
  b.reserve(12000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Les envies de " + esc(pName) + "</h1>\n";
  b += "<p class=\"subtitle\">Découvre ce qui lui ferait plaisir — sans aucune obligation.</p>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Envies à découvrir</h2>\n";
  bool anyOpen = false;
  b += "<ul class=\"wish-list\">\n";
  for (size_t i = g_wishes.size(); i > 0; i--) {
    Wish& w = g_wishes[i - 1];
    if (!partner || w.userId != partner->id || w.status != "open") continue;
    anyOpen = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!anyOpen) b += "<div class=\"empty\">" + esc(pName) + " n'a publié aucune envie disponible pour le moment.</div>\n";
  b += "</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Envies que tu as acceptées</h2>\n";
  bool anyMine = false;
  b += "<ul class=\"wish-list\">\n";
  for (auto& w : g_wishes) {
    if (!partner || w.userId != partner->id || w.status != "accepted" || w.acceptedBy != user.id) continue;
    anyMine = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!anyMine) b += "<div class=\"empty\">Tu n'as accepté aucune envie — prends le temps de découvrir les siennes.</div>\n";
  b += "</section>\n";

  return renderPage("Ses envies", "/partner-wishes", user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /wishes/{} — détail complet et actions de l'envie
// ---------------------------------------------------------------------------
String pageWishDetail(User& user, const Wish& w) {
  User* author = findUser(w.userId);
  User* maker = findUser(w.acceptedBy);
  bool iAmAuthor = (w.userId == user.id);
  bool iAmMaker = (!w.acceptedBy.isEmpty() && w.acceptedBy == user.id);

  String backPath, backLabel;
  if (w.status == "completed") {
    backPath = "/history";
    backLabel = "Retour à notre histoire";
  } else if (w.status == "accepted") {
    backPath = "/exchanges";
    backLabel = "Retour à nos échanges";
  } else if (iAmAuthor) {
    backPath = "/my-wishes";
    backLabel = "Retour à mes envies";
  } else {
    backPath = "/partner-wishes";
    backLabel = "Retour à ses envies";
  }

  String b;
  b.reserve(14000);
  b += "<section class=\"section\">\n<p class=\"hint\"><a href=\"" + backPath + "\">← " + backLabel +
       "</a></p>\n<h1 class=\"section-title\">Détail de l'envie</h1>\n";
  b += "<p class=\"subtitle\">" + esc(w.title) + "</p>\n</section>\n";

  b += "<article class=\"card wish-card\">\n" + wishHead(w) + "<div class=\"wish-meta\">\n";
  b += chipCategory(w) + pointsBadge(w.points) + chipDate(w) + statusChip(w);
  b += "</div>\n";
  if (w.deleteOnCompletion && w.status != "completed") {
    b += "<p class=\"hint\">Cette envie sera supprimée automatiquement après validation par le bénéficiaire. Les points seront crédités avant sa suppression.</p>\n";
  }

  b += "<h2 class=\"detail-title\">Description</h2>\n";
  if (!w.description.isEmpty()) b += "<p class=\"wish-desc\">" + esc(w.description) + "</p>\n";
  else b += "<p class=\"hint\">Aucune description fournie.</p>\n";

  b += "<p class=\"hint\">Bénéficiaire : <strong>" +
       esc(author ? author->displayName : String("?")) + "</strong></p>\n";
  if (!w.acceptedBy.isEmpty()) {
    b += "<p class=\"hint\">Réalisateur/trice : <strong>" +
         esc(maker ? maker->displayName : String("?")) + "</strong></p>\n";
  } else if (w.status == "open") {
    b += "<p class=\"hint\">Aucun volontaire pour le moment.</p>\n";
  }

  if (w.hasCreatedAt) b += "<p class=\"hint\">Publiée le " + formatDateTimeFR(w.createdAt) + ".</p>\n";
  if (w.hasAcceptedAt) b += "<p class=\"hint\">Acceptée le " + formatDateTimeFR(w.acceptedAt) + ".</p>\n";
  if (w.hasCompletedAt) b += "<p class=\"hint\">Terminée le " + formatDateTimeFR(w.completedAt) + ".</p>\n";
  if (w.hasCancelledAt) b += "<p class=\"hint\">Annulée le " + formatDateTimeFR(w.cancelledAt) + ".</p>\n";

  if (w.status == "open") {
    b += "<div class=\"actions\">\n";
    if (iAmAuthor) {
      b += "<a class=\"btn-secondary\" href=\"/wishes/" + esc(w.id) + "/edit\">Modifier</a>\n";
      b += "<form method=\"post\" action=\"/wishes/" + esc(w.id) + "/delete\" class=\"inline-form\" "
           "onsubmit=\"return confirm('Supprimer définitivement cette envie ?')\">"
           "<button type=\"submit\" class=\"btn-danger\">Supprimer</button></form>\n";
    } else {
      b += "<form method=\"post\" action=\"/wishes/" + esc(w.id) + "/accept\" class=\"inline-form\" "
           "onsubmit=\"return confirm('Tu te portes volontaire pour cette envie ? C\'est un engagement libre, sans obligation de date.')\">"
           "<button type=\"submit\" class=\"btn-primary\">Je me porte volontaire</button></form>\n";
    }
    b += "</div>\n";
  } else if (w.status == "accepted") {
    if (iAmAuthor) b += exchangePreview(w);
    b += "<div class=\"actions\">\n";
    if (iAmAuthor) {
      b += "<form method=\"post\" action=\"/wishes/" + esc(w.id) + "/confirm\" class=\"inline-form\">"
           "<button type=\"submit\" class=\"btn-primary\">Oui, c'est fait !</button></form>\n";
    }
    if (iAmMaker) {
      b += "<span class=\"hint\">En attente de la validation de " +
           esc(author ? author->displayName : String("?")) + ".</span>\n";
    }
    if (iAmMaker) {
      b += "<form method=\"post\" action=\"/wishes/" + esc(w.id) + "/abandon\" class=\"inline-form\" "
           "onsubmit=\"return confirm('Tu ne peux finalement pas la réaliser ? Elle redeviendra disponible, sans modifier les jauges.')\">"
           "<button type=\"submit\" class=\"btn-danger\">Je ne peux plus la réaliser</button></form>\n";
    }
    if (iAmAuthor) {
      b += "<form method=\"post\" action=\"/wishes/" + esc(w.id) + "/cancel\" class=\"inline-form\" "
           "onsubmit=\"return confirm('Annuler cette envie ? Aucune jauge ne sera modifiée.')\">"
           "<button type=\"submit\" class=\"btn-danger\">Annuler cette envie</button></form>\n";
    }
    b += "</div>\n";
  } else if (w.status == "completed") {
    if (!w.memoryComment.isEmpty()) b += "<p class=\"moment-quote\">« " + esc(w.memoryComment) + " »</p>\n";
    if (w.legacyV1 || !w.hasGaugeMovement) {
      b += "<p class=\"legacy-note\">Moment conservé depuis l'historique précédent : ses mouvements de jauges ne sont pas disponibles.</p>\n";
    } else {
      b += "<p class=\"hint\">" + String(w.movement.requestedPoints) + " points demandés · " +
           String(w.movement.exchangedPoints) + " points effectivement échangés</p>\n";
      b += movementHtml(w.movement);
    }
  }
  b += "</article>\n";

  return renderPage("Détail de l'envie", backPath, user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /exchanges — accepter, abandonner, confirmer
// ---------------------------------------------------------------------------
String pageExchanges(User& user) {
  String b;
  b.reserve(14000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Nos échanges</h1>\n";
  b += "<p class=\"subtitle\">Les envies acceptées, en cours de réalisation.</p>\n";
  b += "<p class=\"hint\"><a href=\"/history\">Voir les moments déjà partagés →</a></p>\n</section>\n";

  bool any = false;
  b += "<ul class=\"wish-list\">\n";
  for (auto& w : g_wishes) {
    if (w.status != "accepted") continue;
    if (w.userId != user.id && w.acceptedBy != user.id) continue;
    any = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!any) b += "<div class=\"empty\">Aucun engagement en cours. Accepte une envie depuis <a href=\"/partner-wishes\">Ses envies</a>.</div>\n";

  return renderPage("Nos échanges", "/exchanges", user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /history — moments réalisés et mouvements enregistrés
// ---------------------------------------------------------------------------
String pageHistory(User& user) {
  String b;
  b.reserve(14000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Notre histoire</h1>\n";
  b += "<p class=\"subtitle\">Les moments réalisés, les points échangés et la progression de notre Couple.</p>\n";
  b += "<p class=\"hint\"><a href=\"/dashboard\">Retour à l'accueil</a> · <a href=\"/exchanges\">Nos échanges</a></p>\n</section>\n";

  bool any = false;
  b += "<ul class=\"wish-list\">\n";
  for (size_t i = g_wishes.size(); i > 0; i--) {
    Wish& w = g_wishes[i - 1];
    if (w.status != "completed") continue;
    any = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!any) b += "<div class=\"empty\">Aucun moment réalisé pour l'instant. Chaque échange confirmé viendra s'inscrire ici.</div>\n";

  return renderPage("Notre histoire", "/history", user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /messages — messagerie du couple
// ---------------------------------------------------------------------------
String pageMessages(User& user) {
  User* partner = findPartnerOf(user.id);
  String pName = partner ? partner->displayName : String("ton partenaire");
  String b;
  b.reserve(12000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Messages</h1>\n";
  b += "<p class=\"subtitle\">Un mot doux à " + esc(pName) + " quand l'envie te prend.</p>\n</section>\n";

  b += "<section class=\"section\">\n<div class=\"msg-thread\">\n";
  bool any = false;
  for (auto& m : g_messages) {
    bool mine = (m.fromId == user.id);
    if (!mine && m.toId != user.id) continue;
    any = true;
    b += String("<div class=\"msg-row ") + (mine ? "msg-me" : "msg-them") + "\"><div class=\"msg-bubble\">";
    b += esc(m.text);
    if (m.hasCreatedAt) b += "<div class=\"msg-time\">" + formatDateTimeFR(m.createdAt) + "</div>";
    b += "</div></div>\n";
  }
  if (!any) b += "<div class=\"empty\">Aucun message pour l'instant — écris-lui un premier mot doux.</div>\n";
  b += "</div>\n";
  b += "<form class=\"msg-form\" method=\"post\" action=\"/messages\">\n";
  b += "<textarea name=\"text\" maxlength=\"500\" placeholder=\"Ton message...\" required></textarea>\n";
  b += "<button type=\"submit\" class=\"btn-primary\">Envoyer</button>\n</form>\n</section>\n";

  return renderPage("Messages", "/messages", user.id, user.displayName, user.role == "admin", b);
}
