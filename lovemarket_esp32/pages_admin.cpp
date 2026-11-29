#include "pages.h"
#include "ui.h"

// ---------------------------------------------------------------------------
// GET /admin et /admin/gauges — espace réservé à l'administrateur
// ---------------------------------------------------------------------------
static String statusBadge(const Wish& w) {
  if (w.status == "open") return "<span class=\"status status-open\">disponible</span>";
  if (w.status == "accepted") return "<span class=\"status status-accepted\">acceptée</span>";
  if (w.status == "completed") return "<span class=\"status status-completed\">réalisée</span>";
  return "<span class=\"status status-cancelled\">annulée</span>";
}

static String gaugeName(const String& key) {
  if (key == "couple") return "Notre Couple";
  if (key == "him") return "Lui";
  if (key == "her") return "Elle";
  if (key == "settings") return "Configuration";
  if (key == "system") return "Système";
  return esc(key);
}

String pageAdmin(User& user, const String& importStatus) {
  String b;
  b.reserve(18000);
  b += "<section class=\"section\">\n<h1 class=\"section-title\">Administration</h1>\n";
  b += "<p class=\"subtitle\">Espace réservé à Sylvain — jauges, données et configuration.</p>\n";
  if (importStatus == "ok") b += "<div class=\"success\">Import réussi : les données ont été validées puis remplacées.</div>\n";
  if (importStatus == "failed") b += "<div class=\"error\">Import refusé : JSON invalide, données incomplètes ou format non compatible (V1 ou V2).</div>\n";
  b += "<p class=\"hint\"><a href=\"/admin/gauges\">Ouvrir la gestion des jauges</a></p>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Jauges actuelles</h2>\n";
  b += gaugePanel();
  b += "<div class=\"card\">\n<h3 style=\"margin-top:0;\">Ajustement journalisé</h3>\n";
  b += "<p class=\"hint\" style=\"margin-top:0;\">Chaque changement est daté et associé à un motif obligatoire.</p>\n";
  b += "<form method=\"post\" action=\"/admin/gauges\" class=\"form\">\n";
  b += "<input type=\"hidden\" name=\"action\" value=\"adjust\" />\n";
  b += "<label>Jauge<select name=\"gauge\">";
  b += "<option value=\"couple\">Notre Couple</option><option value=\"him\">Lui</option><option value=\"her\">Elle</option>";
  b += "</select></label>\n";
  b += "<label>Nouvelle valeur (0 à 100)<input type=\"number\" name=\"value\" min=\"0\" max=\"100\" step=\"1\" required /></label>\n";
  b += "<label>Motif *<input type=\"text\" name=\"motif\" maxlength=\"300\" placeholder=\"Ex : correction d'un oubli\" required /></label>\n";
  b += "<button type=\"submit\" class=\"btn-primary\">Appliquer et journaliser</button>\n</form>\n</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Réglages des jauges</h2>\n<div class=\"card\">\n";
  b += "<p class=\"hint\" style=\"margin-top:0;\">Ces valeurs initiales servent aux prochaines réinitialisations. Le coefficient indique les points ajoutés à Notre Couple pour chaque point échangé. Seule Notre Couple décroît automatiquement.</p>\n";
  b += "<form method=\"post\" action=\"/admin/gauges\" class=\"form\">\n";
  b += "<input type=\"hidden\" name=\"action\" value=\"settings\" />\n";
  b += "<div class=\"table-wrap\"><table class=\"table\"><tr><th>Réglage</th><th>Valeur</th></tr>\n";
  b += "<tr><td>Couple initial</td><td><input type=\"number\" name=\"coupleInitial\" min=\"0\" max=\"100\" step=\"1\" value=\"" + String(g_gaugeSettings.initial.couple) + "\" required /></td></tr>\n";
  b += "<tr><td>Lui initial</td><td><input type=\"number\" name=\"himInitial\" min=\"0\" max=\"100\" step=\"1\" value=\"" + String(g_gaugeSettings.initial.him) + "\" required /></td></tr>\n";
  b += "<tr><td>Elle initial</td><td><input type=\"number\" name=\"herInitial\" min=\"0\" max=\"100\" step=\"1\" value=\"" + String(g_gaugeSettings.initial.her) + "\" required /></td></tr>\n";
  b += "<tr><td>Coefficient multiplicateur de Couple (% par point)</td><td><input type=\"number\" name=\"coupleMultiplier\" min=\"0\" max=\"100\" step=\"1\" value=\"" + String(g_gaugeSettings.coupleMultiplier) + "\" required /></td></tr>\n";
  b += "<tr><td>Décroissance quotidienne de Couple</td><td><input type=\"number\" name=\"coupleDailyDecay\" min=\"0\" max=\"100\" step=\"1\" value=\"" + String(g_gaugeSettings.coupleDailyDecay) + "\" required /></td></tr>\n";
  b += "</table></div>\n";
  b += "<label>Motif *<input type=\"text\" name=\"motif\" maxlength=\"300\" required /></label>\n";
  b += "<button type=\"submit\" class=\"btn-primary\">Enregistrer la configuration</button>\n</form>\n</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Horloge</h2>\n<div class=\"card\">\n";
  if (g_clock.hasSynced) {
    b += "<p><strong>" + formatDateTimeFR(nowEpoch(), true) + "</strong></p>\n";
    int offset = g_clock.utcOffsetMinutes;
    String offsetText = (offset >= 0 ? "+" : "") + String(offset / 60) + " h";
    if (offset % 60 != 0) offsetText = (offset >= 0 ? "+" : "") + String(offset) + " min";
    b += "<p class=\"hint\">Décalage du navigateur : " + offsetText +
         " · dernière date de décroissance : " + esc(g_clock.lastDecayDate.isEmpty() ? "non initialisée" : g_clock.lastDecayDate) + "</p>\n";
  } else {
    b += "<p class=\"hint\">Horloge non synchronisée. Elle le sera à la prochaine connexion depuis le navigateur.</p>\n";
  }
  b += "</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Journal d'administration</h2>\n<div class=\"card\">\n";
  if (g_adminLog.empty()) {
    b += "<p class=\"hint\" style=\"margin:0;\">Aucune opération administrative enregistrée.</p>\n";
  } else {
    b += "<div class=\"table-wrap\"><table class=\"table\">\n<tr><th>Date</th><th>Administrateur</th><th>Action</th><th>Jauge</th><th>Avant</th><th>Après</th><th>Motif</th></tr>\n";
    int shown = 0;
    for (size_t i = g_adminLog.size(); i > 0 && shown < 20; i--) {
      AdminLogEntry& e = g_adminLog[i - 1];
      shown++;
      User* admin = findUser(e.adminId);
      b += "<tr><td>" + esc(e.hasCreatedAt ? formatDateTimeFR(e.createdAt) : String("-")) + "</td>" +
           "<td>" + esc(admin ? admin->displayName : String(e.adminId)) + "</td>" +
           "<td>" + esc(e.action) + "</td><td>" + gaugeName(e.gauge) + "</td>" +
           "<td>" + String(e.before) + "</td><td>" + String(e.after) + "</td>" +
           "<td>" + esc(e.motif) + "</td></tr>\n";
    }
    b += "</table></div>\n";
  }
  b += "</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Utilisateurs</h2>\n<div class=\"card table-wrap\"><table class=\"table\">\n<tr><th>Utilisateur</th><th>Rôle</th><th>Dernière visite</th></tr>\n";
  for (auto& u : g_users) {
    b += "<tr><td>" + esc(u.displayName) + "</td><td>" + esc(u.role) + "</td><td>" +
         esc(u.hasLastSeenAt ? formatDateTimeFR(u.lastSeenAt) : String("-")) + "</td></tr>\n";
  }
  b += "</table>\n</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Envies et statuts</h2>\n<div class=\"card table-wrap\">\n";
  if (g_wishes.empty()) {
    b += "<p class=\"hint\" style=\"margin:0;\">Aucune envie dans la base.</p>\n";
  } else {
    b += "<table class=\"table\">\n<tr><th>Envie</th><th>Auteur</th><th>Points</th><th>Statut</th><th>Réalisateur</th></tr>\n";
    for (size_t i = g_wishes.size(); i > 0; i--) {
      Wish& w = g_wishes[i - 1];
      User* a = findUser(w.userId);
      User* m = w.acceptedBy.isEmpty() ? nullptr : findUser(w.acceptedBy);
      b += "<tr><td>" + esc(w.title) + "</td><td>" + esc(a ? a->displayName : String("?")) +
           "</td><td>" + String(w.points) + "</td><td>" + statusBadge(w) +
           "</td><td>" + esc(m ? m->displayName : String("-")) + "</td></tr>\n";
    }
    b += "</table>\n";
  }
  b += "</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Catégories d'envies</h2>\n<div class=\"card\">\n";
  for (size_t i = 0; i < g_categories.size(); i++) {
    b += "<div class=\"inline-form\" style=\"margin:4px 0;\">\n<span>" + esc(g_categories[i].name) + "</span>\n";
    b += "<form method=\"post\" action=\"/admin/categories\" class=\"inline-form\" "
         "onsubmit=\"return confirm('Supprimer cette catégorie ? Les envies déjà publiées la conservent.')\">"
         "<input type=\"hidden\" name=\"action\" value=\"delete\" />"
         "<input type=\"hidden\" name=\"index\" value=\"" + String((int)i) + "\" />"
         "<button type=\"submit\" class=\"btn-danger\">Supprimer</button></form>\n</div>\n";
  }
  b += "<form method=\"post\" action=\"/admin/categories\" class=\"form\">\n";
  b += "<input type=\"hidden\" name=\"action\" value=\"add\" />\n";
  b += "<label>Nouvelle catégorie<input type=\"text\" name=\"name\" maxlength=\"80\" placeholder=\"Ex : Voyages\" required /></label>\n";
  b += "<button type=\"submit\" class=\"btn-primary\">Ajouter</button>\n</form>\n</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Données et sauvegardes</h2>\n<div class=\"card\">\n<div class=\"actions\">\n";
  b += "<a class=\"btn-secondary\" href=\"/admin/export\" download=\"data.json\">Exporter data.json</a>\n";
  if (hasV1Backup()) b += "<a class=\"btn-secondary\" href=\"/admin/backup-v1\" download=\"data_v1_backup.json\">Exporter la sauvegarde V1</a>\n";
  if (hasLegacyArchive()) b += "<a class=\"btn-secondary\" href=\"/admin/legacy\" download=\"legacy.json\">Exporter l'archive V0</a>\n";
  b += "</div>\n";
  b += "<form method=\"post\" action=\"/admin/import\" class=\"form\">\n";
  b += "<label>Import (JSON complet)<textarea name=\"data\" rows=\"5\" "
       "placeholder=\"Coller ici un data.json au format V1 ou V2\" required></textarea></label>\n";
  b += "<button type=\"submit\" class=\"btn-primary\">Valider et importer</button>\n</form>\n";
  b += "<p class=\"hint\">Un import V1 est d'abord migré sur une copie temporaire. La sauvegarde V1 existante n'est jamais écrasée.</p>\n</div>\n</section>\n";

  b += "<section class=\"section\">\n<h2 class=\"section-title\">Réinitialisations</h2>\n<div class=\"card\">\n";
  b += "<form method=\"post\" action=\"/admin/reset\" class=\"form\">\n<label>Portée<select name=\"scope\">\n";
  b += "<option value=\"notifications\">Notifications uniquement</option>\n";
  b += "<option value=\"wishes\">Envies disponibles (historique conservé)</option>\n";
  b += "<option value=\"all\">Toute l'activité (envies, notifications, journal et jauges)</option>\n";
  b += "</select></label>\n";
  b += "<label style=\"color:#9c3d3d;\"><input type=\"checkbox\" name=\"confirm\" value=\"yes\" style=\"width:auto;margin-right:8px;\" /> "
       "Je confirme explicitement cette réinitialisation (irréversible)</label>\n";
  b += "<button type=\"submit\" class=\"btn-danger\">Réinitialiser</button>\n</form>\n</div>\n</section>\n";

  return renderPage("Administration", "/admin", user.id, user.displayName, user.role == "admin", b);
}
