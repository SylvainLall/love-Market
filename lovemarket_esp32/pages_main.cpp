#include "pages.h"
#include "ui.h"
#include "ideas.h"

// ---------------------------------------------------------------------------
// GET /login — choix du profil, mot de passe et synchronisation de l'horloge
// ---------------------------------------------------------------------------
String pageLogin(const String& error) {
  String body;
  body.reserve(4000);
  body += "<main class=\"page\">\n<section class=\"center-card\">\n<div class=\"card card-login\">\n";
  body += "<h1 class=\"title\">Love Market</h1>\n";
  body += "<p class=\"subtitle\" style=\"text-align:center;\">Tes envies. Mes envies. Nos plaisirs.</p>\n";
  if (!error.isEmpty()) body += "<div class=\"error\">" + esc(error) + "</div>\n";
  body += "<form method=\"post\" action=\"/login\" id=\"loginForm\" class=\"form\" onsubmit=\"return checkForm()\">\n";
  body += "<input type=\"hidden\" name=\"userId\" id=\"userId\" value=\"\" />\n";
  body += "<input type=\"hidden\" name=\"clientEpoch\" id=\"clientEpoch\" value=\"\" />\n";
  body += "<input type=\"hidden\" name=\"clientOffset\" id=\"clientOffset\" value=\"\" />\n";
  body += "<div class=\"user-select\">\n";
  body += "<button type=\"button\" class=\"user-btn\" onclick=\"pickUser('Alice', this)\"><span class=\"user-mono\">A</span><span class=\"user-name\">Alice</span></button>\n";
  body += "<button type=\"button\" class=\"user-btn\" onclick=\"pickUser('Sylvain', this)\"><span class=\"user-mono\">S</span><span class=\"user-name\">Sylvain</span></button>\n";
  body += "</div>\n";
  body += "<label>Mot de passe<input type=\"password\" name=\"password\" id=\"password\" placeholder=\"Ton mot de passe\" required /></label>\n";
  body += "<button type=\"submit\" class=\"btn-primary btn-full\">Se connecter</button>\n</form>\n";
  body += "</div>\n</section>\n</main>\n";
  body += R"JSEND(<script>
function pickUser(id, btn){
  document.getElementById('userId').value = id;
  document.querySelectorAll('.user-btn').forEach(function(b){ b.classList.remove('selected'); });
  btn.classList.add('selected');
  document.getElementById('password').focus();
}
function checkForm(){
  if (!document.getElementById('userId').value) {
    alert("Choisis d'abord Alice ou Sylvain");
    return false;
  }
  document.getElementById('clientEpoch').value = Math.floor(Date.now() / 1000);
  document.getElementById('clientOffset').value = -new Date().getTimezoneOffset();
  return true;
}
</script>
)JSEND";

  String head = "<title>Connexion - Love Market</title>\n<link rel=\"stylesheet\" href=\"/style.css\"/>\n";
  return renderBarePage(head, body);
}

// ---------------------------------------------------------------------------
// GET /dashboard — accueil chaleureux et trois jauges coopératives
// ---------------------------------------------------------------------------
String pageHome(User& user, const String& error, const String& success) {
  User* partner = findPartnerOf(user.id);

  std::vector<Wish*> partnerOpen;
  for (size_t i = g_wishes.size(); i > 0; i--) {
    Wish& w = g_wishes[i - 1];
    if (partner && w.userId == partner->id && w.status == "open") partnerOpen.push_back(&w);
  }

  std::vector<Wish*> engagements;
  for (size_t i = g_wishes.size(); i > 0; i--) {
    Wish& w = g_wishes[i - 1];
    if (w.status == "accepted" && (w.userId == user.id || w.acceptedBy == user.id)) engagements.push_back(&w);
  }

  String message;
  if (!partnerOpen.empty()) {
    message = String(partner ? partner->displayName : "Ton partenaire") + " a peut-être une envie à te faire découvrir.";
  } else if (!engagements.empty()) {
    message = "Un engagement est en cours — doucement, sans pression.";
  } else {
    message = "Qu'est-ce qui te ferait plaisir en ce moment ?";
  }

  String b;
  b.reserve(16000);
  if (!error.isEmpty()) b += "<div class=\"error\">" + esc(error) + "</div>\n";
  if (!success.isEmpty()) {
    String cssClass = success.indexOf("Lui ") >= 0 ? "success success-recap" : "success";
    b += "<div class=\"" + cssClass + "\">" + esc(success) + "</div>\n";
  }

  if (user.hasLastSeenAt) {
    time_t last = user.lastSeenAt;
    int nNewW = 0, nVol = 0, nConfirm = 0, nDone = 0;
    for (auto& w : g_wishes) {
      if (partner && w.userId == partner->id && w.status == "open" &&
          w.hasCreatedAt && w.createdAt > last) nNewW++;
      if (w.userId == user.id && w.hasAcceptedAt && w.acceptedAt > last) nVol++;
      if (w.userId == user.id && w.status == "accepted" && w.hasAcceptedAt && w.acceptedAt > last) nConfirm++;
      if (w.status == "completed" && w.hasCompletedAt && w.completedAt > last &&
          (w.userId == user.id || w.acceptedBy == user.id)) nDone++;
    }
    String since;
    if (nNewW > 0) since += String(nNewW) + " nouvelle" + (nNewW > 1 ? "s" : "") +
                          " envie" + (nNewW > 1 ? "s" : "") + " de " +
                          esc(partner ? partner->displayName : String("ton partenaire")) + " · ";
    if (nVol > 0) since += String(nVol) + " volontaire" + (nVol > 1 ? "s" : "") + " sur tes envies · ";
    if (nConfirm > 0) since += String(nConfirm) + " envie" + (nConfirm > 1 ? "s" : "") + " à confirmer · ";
    if (nDone > 0) since += String(nDone) + " moment" + (nDone > 1 ? "s" : "") + " confirmé" + (nDone > 1 ? "s" : "") + " · ";
    if (!since.isEmpty()) b += "<div class=\"since-banner\">Depuis ta dernière visite : " +
                               since.substring(0, since.length() - 4) + "</div>\n";
  }

  bool hadLastSeen = user.hasLastSeenAt;
  time_t previousLastSeen = user.lastSeenAt;
  time_t nowSeen = nowEpoch();
  if (!user.hasLastSeenAt || user.lastSeenAt != nowSeen) {
    user.hasLastSeenAt = true;
    user.lastSeenAt = nowSeen;
    if (!saveStore()) {
      user.hasLastSeenAt = hadLastSeen;
      user.lastSeenAt = previousLastSeen;
    }
  }

  b += "<div class=\"home-hero\">\n<h1>Bonjour " + esc(user.displayName) + "</h1>\n";
  b += "<p>" + esc(message) + "</p>\n";
  b += "<a class=\"btn-primary\" href=\"/wishes/new\">Ajouter une envie</a>\n</div>\n";
  b += gaugePanel();

  if (!partnerOpen.empty()) {
    Wish* star = partnerOpen.back();
    b += "<div class=\"vedette\">\n<span class=\"vedette-label\">La vedette de la semaine</span>\n";
    b += "<div class=\"wish-head\"><span class=\"wish-ico\">" + wishIcon(star->icon, star->category) +
         "</span><h3 class=\"vedette-title\">" + esc(star->title) + "</h3></div>\n";
    b += pointsBadge(star->points);
    b += "<a class=\"btn-secondary btn-sm\" href=\"/wishes/" + esc(star->id) +
         "\">Voir le détail</a>\n</div>\n";
  }

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Les envies de " +
       esc(partner ? partner->displayName : String("ton partenaire")) + "</h2>\n";
  if (partnerOpen.empty()) {
    b += "<div class=\"empty\">Aucune envie publiée pour le moment — c'est le bon moment pour en parler ce soir.</div>\n";
  } else {
    b += "<ul class=\"wish-list\">\n";
    size_t shown = 0;
    for (Wish* w : partnerOpen) {
      if (shown >= 3) break;
      shown++;
      b += wishListItem(*w);
    }
    b += "</ul>\n<p class=\"hint\"><a href=\"/partner-wishes\">Voir toutes ses envies →</a></p>\n";
  }
  b += "</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Nos engagements en cours</h2>\n";
  if (engagements.empty()) {
    b += "<div class=\"empty\">Aucun engagement en cours. Chaque chose en son temps.</div>\n";
  } else {
    b += "<ul class=\"wish-list\">\n";
    size_t shown = 0;
    for (Wish* w : engagements) {
      if (shown >= 3) break;
      shown++;
      b += wishListItem(*w);
    }
    b += "</ul>\n<p class=\"hint\"><a href=\"/exchanges\">Voir nos échanges →</a></p>\n";
  }
  b += "</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">L'inspiration du jour</h2>\n";
  b += "<p class=\"subtitle\">Une pioche parmi " + String(ideasCount()) + " idées, renouvelée à chaque visite.</p>\n<div class=\"mini-list\">\n";
  int picked[3];
  int ideaShown = ideasCount() < 3 ? (int)ideasCount() : 3;
  for (int i = 0; i < ideaShown; i++) {
    int r;
    bool dup;
    do {
      r = (int)random(0, ideasCount());
      dup = false;
      for (int j = 0; j < i; j++) if (picked[j] == r) { dup = true; break; }
    } while (dup);
    picked[i] = r;
    b += "<div class=\"mini-card\">\n<span class=\"idea-cat\">" + esc(ideaCategory(r)) + "</span>\n";
    b += "<span class=\"idea-title\">" + esc(ideaTitle(r)) + "</span>\n";
    b += "<a class=\"btn-secondary btn-sm\" href=\"/wishes/new?idea=" + String(r) + "\">Utiliser cette idée</a>\n</div>\n";
  }
  b += "</div>\n</section>\n";

  b += "<div class=\"footer-quiet\">" + String(countCompletedWishes()) +
       (countCompletedWishes() > 1 ? " moments partagés" : " moment partagé") +
       " · <a href=\"/history\">Voir notre histoire</a></div>\n";

  return renderPage("Accueil", "/dashboard", user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /my-wishes — rubrique « Mes envies »
// ---------------------------------------------------------------------------
String pageMyWishes(User& user) {
  User* partner = findPartnerOf(user.id);
  String b;
  b.reserve(12000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Mes envies</h1>\n";
  b += "<p class=\"subtitle\">Ce que tu aimerais vivre, recevoir ou partager.</p>\n";
  b += "<a class=\"btn-primary btn-full\" href=\"/wishes/new\">Ajouter une envie</a>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Envies disponibles</h2>\n";
  bool anyOpen = false;
  b += "<ul class=\"wish-list\">\n";
  for (auto& w : g_wishes) {
    if (w.userId != user.id || w.status != "open") continue;
    anyOpen = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!anyOpen) b += "<div class=\"empty\">Aucune envie disponible — publie ta première envie !</div>\n";
  b += "</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Envies acceptées par " +
       esc(partner ? partner->displayName : String("ton partenaire")) + "</h2>\n";
  bool anyAccepted = false;
  b += "<ul class=\"wish-list\">\n";
  for (auto& w : g_wishes) {
    if (w.userId != user.id || w.status != "accepted") continue;
    anyAccepted = true;
    b += wishListItem(w);
  }
  b += "</ul>\n";
  if (!anyAccepted) b += "<div class=\"empty\">Aucune envie acceptée pour l'instant.</div>\n";
  b += "</section>\n";

  b += "<p class=\"footer-quiet\"><a href=\"/history\">Voir les moments déjà partagés →</a></p>\n";
  return renderPage("Mes envies", "/my-wishes", user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// GET /wishes/new et GET /wishes/{}/edit — création / modification
// ---------------------------------------------------------------------------
String pageWishForm(User& user, Wish* wish, int ideaIndex) {
  bool isEdit = (wish != nullptr);
  String action = isEdit ? "/wishes/" + wish->id + "/edit" : String("/wishes");
  int points = isEdit ? wish->points : 3;
  String title = isEdit ? wish->title : String("");
  String category = isEdit ? wish->category : String("");
  if (!isEdit && ideaIndex >= 0 && ideaIndex < ideasCount()) {
    title = ideaTitle(ideaIndex);
    category = ideaCategory(ideaIndex);
  }

  String b;
  b.reserve(15000);
  b += "<section class=\"section\">\n";
  b += isEdit ? "<h1 class=\"section-title\">Modifier mon envie</h1>\n"
              : "<h1 class=\"section-title\">Nouvelle envie</h1>\n";
  b += "<p class=\"subtitle\">Quelque chose que tu aimerais vivre, recevoir ou partager.</p>\n";
  b += "<div class=\"card\">\n<form method=\"post\" action=\"" + action + "\" class=\"form\">\n";
  b += "<label>Titre *<input type=\"text\" name=\"title\" maxlength=\"200\" "
       "placeholder=\"Ex : un dîner aux chandelles, une soirée cinéma cosy\" value=\"" + esc(title) + "\" required /></label>\n";
  b += "<label>Description<textarea name=\"description\" rows=\"3\" maxlength=\"2000\" "
       "placeholder=\"Ce qui compte pour toi : l'ambiance, les détails, l'intention\">" +
       (isEdit ? esc(wish->description) : String("")) + "</textarea></label>\n";
  b += "<label>Catégorie (facultatif)<select name=\"category\">" + categoryOptions(category) + "</select></label>\n";

  String curIcon = isEdit ? wish->icon : String("");
  b += "<div class=\"form-block\"><span class=\"label-text\">Vignette (facultatif)</span><div class=\"icon-pick\">\n";
  b += "<label class=\"ipick\"><input type=\"radio\" name=\"icon\" value=\"\"" +
       (curIcon.isEmpty() ? String(" checked") : String("")) +
       "\" /><span class=\"ipick-box\">" + categoryIcon(category) +
       "<span class=\"ipick-name\">de la cat&eacute;gorie</span></span></label>\n";
  for (int i = 0; i < wishIconCount(); i++) {
    b += "<label class=\"ipick\"><input type=\"radio\" name=\"icon\" value=\"" + wishIconId(i) + "\"" +
         (curIcon == wishIconId(i) ? String(" checked") : String("")) +
         "\" /><span class=\"ipick-box\">" + wishIconSvg(i) +
         "<span class=\"ipick-name\">" + wishIconLabel(i) + "</span></span></label>\n";
  }
  b += "</div><span class=\"hint\">Sans choix, c'est la vignette de la catégorie qui s'affiche sur la carte.</span></div>\n";

  b += "<div class=\"form-block\"><span class=\"label-text\">Intensité de l'envie *</span>";
  b += "<div class=\"points-control\"><input type=\"range\" id=\"pointsRange\" name=\"points\" min=\"1\" max=\"10\" step=\"1\" value=\"" +
       String(points) + "\" oninput=\"updatePoints(this.value)\" required />";
  b += "<output id=\"pointsOutput\" for=\"pointsRange\">" + String(points) +
       (points == 1 ? " point" : " points") + "</output></div>";
  b += "<span class=\"hint\">De 1 à 10 points. À la validation, le réalisateur gagne autant de points que le bénéficiaire en perd, dans la limite des jauges. " + coupleProgressionHint() + "</span></div>\n";
  b += "<label>Date ou période souhaitée<input type=\"text\" name=\"desiredDate\" maxlength=\"100\" "
       "placeholder=\"Ex : dès que possible, le week-end du 12...\" value=\"" +
       (isEdit ? esc(wish->desiredDate) : String("")) + "\" /></label>\n";
  b += "<label class=\"check\"><input type=\"checkbox\" name=\"deleteOnCompletion\" value=\"1\"" +
       (isEdit && wish->deleteOnCompletion ? String(" checked") : String("")) +
       " /> <span>Supprimer l'envie quand elle est réalisée</span></label>\n";
  b += "<p class=\"hint\">Les points seront crédités avant la suppression automatique de l'envie.</p>\n";
  b += "<button type=\"submit\" class=\"btn-primary btn-full\">" +
       (isEdit ? String("Enregistrer") : String("Publier mon envie")) + "</button>\n";
  b += "<a class=\"btn-secondary btn-full\" href=\"/my-wishes\">Annuler</a>\n";
  b += "</form>\n</div>\n</section>\n";
  b += R"JSEND(<script>
function updatePoints(value){
  var n = parseInt(value, 10);
  document.getElementById('pointsOutput').textContent = n + (n === 1 ? ' point' : ' points');
}
</script>
)JSEND";

  return renderPage(isEdit ? "Modifier une envie" : "Nouvelle envie", "/my-wishes",
                    user.id, user.displayName, user.role == "admin", b);
}

// ---------------------------------------------------------------------------
// 404
// ---------------------------------------------------------------------------
String page404() {
  String head = "<title>Page introuvable - Love Market</title>\n<link rel=\"stylesheet\" href=\"/style.css\"/>\n";
  String body = "<main class=\"page\"><section class=\"center-card\"><div class=\"card card-login\">"
                "<h1 class=\"title\">Page introuvable</h1>"
                "<p class=\"subtitle\">Le lien demandé n'existe pas sur ce serveur Love Market.</p>"
                "<a class=\"btn-primary\" href=\"/\">Retour à l'accueil</a></div></section></main>";
  return renderBarePage(head, body);
}
