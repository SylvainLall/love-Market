// ===========================================================================
// Love Market V2 pour ESP32-S3 (N16R8) — application « envies »
//
// Philosophie : « Tes envies. Mes envies. Nos plaisirs. »
//   1. Chacun publie une envie de 1 à 10 points.
//   2. Le partenaire découvre et accepte librement.
//   3. Seul le bénéficiaire valide la réalisation : les points sont échangés
//      une seule fois et Notre Couple progresse de 10 % par point échangé.
//
// - Serveur HTTP embarqué (WebServer.h, bibliothèque standard ESP32)
// - Connexion WiFi à la box uniquement (mode station, IP fixe 192.168.1.80)
// - Données persistées dans LittleFS (/data.json, écriture atomique + /data.bak)
// - Interfaces HTML embarquées en PROGMEM (style.css + favicon)
//
// Réglages IDE Arduino (carte "ESP32S3 Dev Module") :
//   Flash Size      : 16MB
//   Partition Scheme: Custom (fichier partitions.csv du sketch)
//   PSRAM           : OPI PSRAM                          [N16R8 = PSRAM octal]
//   CPU Frequency   : 240MHz
// Bibliothèque requise (Library Manager) : "ArduinoJson" de Benoit Blanchon (v7)
// ===========================================================================

#include <WiFi.h>
#include <WebServer.h>
#include "uri/UriBraces.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <stdlib.h>
#include "model.h"
#include "ui.h"
#include "pages.h"

static const char* STA_SSID = "SFR_AD68";
static const char* STA_PASS = "6vaq64vvba6hbi97bjsq";
static const int LED_PIN = 48;

WebServer server(80);

// ---------------------------------------------------------------------------
// Session courante et messages flash
// ---------------------------------------------------------------------------
static String getCookieToken() {
  String cookie = server.header("Cookie");
  if (cookie.isEmpty()) return "";
  int pos = cookie.indexOf("lm_sid=");
  if (pos < 0) return "";
  int start = pos + 7;
  int end = cookie.indexOf(';', start);
  if (end < 0) end = cookie.length();
  String token = cookie.substring(start, end);
  token.trim();
  return token;
}

static User* currentUser() {
  Session* s = sessionFind(getCookieToken());
  if (!s) return nullptr;
  return findUser(s->userId);
}

static Session* currentSession() {
  return sessionFind(getCookieToken());
}

static void redirect(const String& url) {
  server.sendHeader("Location", url, true);
  server.send(302, "text/plain", "");
}

static void takeFlash(String& err, String& ok) {
  Session* s = currentSession();
  if (s) { err = s->flashError; ok = s->flashSuccess; s->flashError = ""; s->flashSuccess = ""; }
  else   { err = ""; ok = ""; }
}

static void flashError(const String& msg) {
  Session* s = currentSession();
  if (s) s->flashError = msg;
}

static void flashSuccess(const String& msg) {
  Session* s = currentSession();
  if (s) s->flashSuccess = msg;
}

static bool isAdmin(User* user) {
  return user && user->role == "admin";
}

static bool canViewWish(const User& user, const Wish& wish) {
  if (wish.userId == user.id || wish.acceptedBy == user.id) return true;
  User* partner = findPartnerOf(user.id);
  return partner && wish.userId == partner->id &&
         (wish.status == "open" || wish.status == "completed");
}

// ---------------------------------------------------------------------------
// Validation et restauration mémoire des opérations de route
// ---------------------------------------------------------------------------
static bool parseBoundedInt(const String& raw, int minimum, int maximum, int& out) {
  String value = raw;
  value.trim();
  if (value.isEmpty()) return false;
  char* end = nullptr;
  long parsed = strtol(value.c_str(), &end, 10);
  if (end == value.c_str() || *end != '\0' || parsed < minimum || parsed > maximum) return false;
  out = (int)parsed;
  return true;
}

static String limitedText(const String& raw, size_t maximum) {
  String value = raw;
  value.trim();
  if (value.length() > maximum) value = value.substring(0, maximum);
  return value;
}

static bool isKnownCategory(const String& cat) {
  for (auto& c : g_categories) if (c.name == cat) return true;
  return false;
}

static String sanitizeCategory(const String& cat) {
  String value = cat;
  value.trim();
  return isKnownCategory(value) ? value : String("");
}

static bool persistOrRollback(const StoreSnapshot& previous, const String& errorMessage) {
  if (saveStore()) return true;
  restoreStore(previous);
  flashError(errorMessage);
  return false;
}

static void handleAdminPage() {
  User* user = currentUser();
  if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
  String importStatus = server.hasArg("import") ? server.arg("import") : String("");
  server.send(200, "text/html", pageAdmin(*user, importStatus));
}

// ---------------------------------------------------------------------------
// Routes
// ---------------------------------------------------------------------------
void setupRoutes() {
  server.on("/style.css", HTTP_GET, []() { server.send_P(200, "text/css", LM_STYLE_CSS); });
  server.on("/favicon.svg", HTTP_GET, []() { server.send_P(200, "image/svg+xml", LM_FAVICON_SVG); });
  server.on("/favicon.ico", HTTP_GET, []() { server.send_P(200, "image/svg+xml", LM_FAVICON_SVG); });

  server.on("/", HTTP_GET, []() {
    if (!currentUser()) redirect("/login");
    else redirect("/dashboard");
  });

  server.on("/login", HTTP_GET, []() {
    if (currentUser()) return redirect("/dashboard");
    server.send(200, "text/html", pageLogin(""));
  });

  static uint8_t loginFails = 0;
  server.on("/login", HTTP_POST, []() {
    String userId = server.arg("userId");
    String password = server.arg("password");
    User* u = findUser(userId);
    if (!u || !verifyPassword(*u, password)) {
      loginFails = (loginFails < 6) ? loginFails + 1 : 6;
      uint32_t wait = (uint32_t)1 << (loginFails - 1);
      if (wait > 30) wait = 30;
      delay(wait * 1000);
      server.send(200, "text/html", pageLogin("Identifiants incorrects"));
      return;
    }

    String authenticatedId = u->id;
    bool hasEpoch = server.hasArg("clientEpoch");
    bool hasOffset = server.hasArg("clientOffset");
    if (hasEpoch != hasOffset) {
      server.send(200, "text/html", pageLogin("Synchronisation de l'horloge incomplète."));
      return;
    }
    if (hasEpoch) {
      String epochRaw = server.arg("clientEpoch");
      epochRaw.trim();
      char* end = nullptr;
      long long epoch = strtoll(epochRaw.c_str(), &end, 10);
      int offset = 0;
      if (epochRaw.isEmpty() || end == epochRaw.c_str() || *end != '\0' ||
          !parseBoundedInt(server.arg("clientOffset"), -840, 840, offset) ||
          !syncClockFromClient((time_t)epoch, offset)) {
        server.send(200, "text/html", pageLogin("Horloge du navigateur invalide ou non enregistrable."));
        return;
      }
    }
    applyDailyDecayIfNeeded();
    loginFails = 0;
    Session* s = sessionCreate(authenticatedId);
    server.sendHeader("Set-Cookie", String("lm_sid=") + s->token + "; Path=/; HttpOnly; SameSite=Lax");
    redirect("/dashboard");
  });

  server.on("/logout", HTTP_GET, []() {
    sessionDestroy(getCookieToken());
    server.sendHeader("Set-Cookie", String("lm_sid=; Path=/; HttpOnly; Max-Age=0"));
    redirect("/login");
  });

  server.on("/dashboard", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    String err, ok;
    takeFlash(err, ok);
    server.send(200, "text/html", pageHome(*user, err, ok));
  });

  server.on("/history", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    server.send(200, "text/html", pageHistory(*user));
  });

  server.on("/my-wishes", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    markRubriqueNotificationsRead(user->id, RUBRIQUE_EXCHANGES);
    server.send(200, "text/html", pageMyWishes(*user));
  });

  server.on("/wishes/new", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    int ideaIdx = server.hasArg("idea") ? server.arg("idea").toInt() : -1;
    server.send(200, "text/html", pageWishForm(*user, nullptr, ideaIdx));
  });

  server.on(UriBraces("/wishes/{}"), HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || !canViewWish(*user, *w)) {
      server.send(404, "text/html", page404());
      return;
    }
    server.send(200, "text/html", pageWishDetail(*user, *w));
  });

  server.on("/wishes", HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    User* partner = findPartnerOf(user->id);
    String title = limitedText(server.arg("title"), 200);
    String category = server.arg("category");
    category.trim();
    int points = 0;
    if (title.isEmpty()) {
      flashError("Le titre est obligatoire.");
      return redirect("/wishes/new");
    }
    if (!parseBoundedInt(server.arg("points"), 1, MAX_WISH_POINTS, points)) {
      flashError("L'intensité doit être un nombre entier de 1 à 10 points.");
      return redirect("/wishes/new");
    }
    if (!category.isEmpty() && !isKnownCategory(category)) {
      flashError("Cette catégorie n'existe pas. Choisis « Sans catégorie » ou une catégorie proposée.");
      return redirect("/wishes/new");
    }
    if (!partner) {
      flashError("Le partenaire est introuvable.");
      return redirect("/wishes/new");
    }

    StoreSnapshot previous = captureStore();
    Wish* w = createWish(user->id, title, limitedText(server.arg("description"), 2000),
                         sanitizeCategory(category), points, limitedText(server.arg("desiredDate"), 100));
    w->icon = sanitizeWishIcon(server.arg("icon"));
    w->deleteOnCompletion = server.hasArg("deleteOnCompletion");
    addNotification(partner->id, "new_wish", w->id,
                    user->displayName + " a publié une nouvelle envie : « " + w->title + " »");
    if (!persistOrRollback(previous, "L'envie n'a pas pu être enregistrée.")) return redirect("/my-wishes");
    flashSuccess("Ton envie a été publiée. Elle attend d'être découverte !");
    redirect("/my-wishes");
  });

  server.on(UriBraces("/wishes/{}/edit"), HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || w->userId != user->id || w->status != "open") return redirect("/my-wishes");
    server.send(200, "text/html", pageWishForm(*user, w));
  });

  server.on(UriBraces("/wishes/{}/edit"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || w->userId != user->id || w->status != "open") return redirect("/my-wishes");
    String title = limitedText(server.arg("title"), 200);
    String category = server.arg("category");
    category.trim();
    int points = 0;
    if (title.isEmpty()) {
      flashError("Le titre est obligatoire.");
      return redirect("/wishes/" + w->id + "/edit");
    }
    if (!parseBoundedInt(server.arg("points"), 1, MAX_WISH_POINTS, points)) {
      flashError("L'intensité doit être un nombre entier de 1 à 10 points.");
      return redirect("/wishes/" + w->id + "/edit");
    }
    if (!category.isEmpty() && !isKnownCategory(category)) {
      flashError("Cette catégorie n'existe pas.");
      return redirect("/wishes/" + w->id + "/edit");
    }

    StoreSnapshot previous = captureStore();
    w->title = title;
    w->description = limitedText(server.arg("description"), 2000);
    w->category = sanitizeCategory(category);
    w->points = points;
    w->desiredDate = limitedText(server.arg("desiredDate"), 100);
    w->icon = sanitizeWishIcon(server.arg("icon"));
    w->deleteOnCompletion = server.hasArg("deleteOnCompletion");
    if (!persistOrRollback(previous, "La modification n'a pas pu être enregistrée.")) return redirect("/my-wishes");
    flashSuccess("Ton envie a été modifiée.");
    redirect("/my-wishes");
  });

  server.on(UriBraces("/wishes/{}/delete"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (w && w->userId == user->id && w->status == "open") {
      StoreSnapshot previous = captureStore();
      String wishId = w->id;
      for (size_t i = 0; i < g_wishes.size(); i++) {
        if (g_wishes[i].id == wishId) { g_wishes.erase(g_wishes.begin() + i); break; }
      }
      for (size_t i = g_notifications.size(); i > 0; i--) {
        if (g_notifications[i - 1].wishId == wishId) g_notifications.erase(g_notifications.begin() + (i - 1));
      }
      if (!persistOrRollback(previous, "La suppression n'a pas pu être enregistrée.")) return redirect("/my-wishes");
      flashSuccess("L'envie a été supprimée.");
    }
    redirect("/my-wishes");
  });

  server.on("/partner-wishes", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    StoreSnapshot previous = captureStore();
    bool changed = false;
    for (auto& w : g_wishes) {
      if (w.status != "open" || w.userId == user->id) continue;
      bool already = false;
      for (auto& r : w.readBy) if (r == user->id) { already = true; break; }
      if (!already) { w.readBy.push_back(user->id); changed = true; }
    }
    if (changed && !persistOrRollback(previous, "Les lectures n'ont pas pu être enregistrées.")) return redirect("/dashboard");
    markRubriqueNotificationsRead(user->id, RUBRIQUE_PARTNER);
    server.send(200, "text/html", pagePartnerWishes(*user));
  });

  server.on(UriBraces("/wishes/{}/accept"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || w->status != "open" || w->userId == user->id) {
      flashError("Cette envie n'est plus disponible.");
      return redirect("/partner-wishes");
    }
    StoreSnapshot previous = captureStore();
    w->status = "accepted";
    w->acceptedBy = user->id;
    w->hasAcceptedAt = true;
    w->acceptedAt = nowEpoch();
    addNotification(w->userId, "wish_accepted", w->id,
                    user->displayName + " se porte volontaire pour réaliser « " + w->title + " »");
    if (!persistOrRollback(previous, "L'engagement n'a pas pu être enregistré.")) return redirect("/exchanges");
    flashSuccess("Tu as accepté cette envie — c'est un engagement libre, à ton rythme.");
    redirect("/exchanges");
  });

  server.on("/exchanges", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    markRubriqueNotificationsRead(user->id, RUBRIQUE_EXCHANGES);
    server.send(200, "text/html", pageExchanges(*user));
  });

  server.on("/messages", HTTP_GET, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    markMessagesRead(user->id);
    server.send(200, "text/html", pageMessages(*user));
  });

  server.on("/messages", HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    String text = limitedText(server.arg("text"), 500);
    User* partner = findPartnerOf(user->id);
    if (!text.isEmpty() && partner) {
      StoreSnapshot previous = captureStore();
      addMessage(user->id, partner->id, text);
      if (!persistOrRollback(previous, "Le message n'a pas pu être enregistré.")) return redirect("/messages");
    }
    redirect("/messages");
  });

  server.on(UriBraces("/wishes/{}/confirm"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* wish = findWish(server.pathArg(0));
    bool deleteAfterCompletion = wish && wish->deleteOnCompletion;
    GaugeMovement movement;
    String error;
    if (!confirmWish(server.pathArg(0), user->id, movement, error)) {
      flashError(error);
      return redirect("/exchanges");
    }
    auto signedNumber = [](int value) { return (value >= 0 ? String("+") : String("")) + String(value); };
    String recap = "Lui " + signedNumber(movement.himDelta) +
                   " · Elle " + signedNumber(movement.herDelta) +
                   " · Couple " + signedNumber(movement.coupleDelta);
    String message = movement.exchangedPoints > 0
                       ? "Merci pour ce moment partagé !"
                       : "Merci pour ce moment partagé ! Les jauges étaient déjà à leur limite.";
    if (deleteAfterCompletion) message += " L'envie a été supprimée automatiquement.";
    flashSuccess(recap + " — " + message);
    redirect("/dashboard");
  });

  server.on(UriBraces("/wishes/{}/abandon"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || w->status != "accepted" || w->acceptedBy != user->id) return redirect("/exchanges");
    StoreSnapshot previous = captureStore();
    w->status = "open";
    w->acceptedBy = "";
    w->hasAcceptedAt = false;
    w->acceptedAt = 0;
    addNotification(w->userId, "wish_abandoned", w->id,
                    user->displayName + " ne pourra pas réaliser « " + w->title +
                    " ». L'envie est de nouveau disponible.");
    if (!persistOrRollback(previous, "L'abandon n'a pas pu être enregistré.")) return redirect("/exchanges");
    flashSuccess("L'envie est de nouveau disponible. Aucune jauge n'a été modifiée.");
    redirect("/exchanges");
  });

  server.on(UriBraces("/wishes/{}/cancel"), HTTP_POST, []() {
    User* user = currentUser();
    if (!user) return redirect("/login");
    Wish* w = findWish(server.pathArg(0));
    if (!w || w->status != "accepted" || w->userId != user->id) return redirect("/exchanges");
    StoreSnapshot previous = captureStore();
    w->status = "cancelled";
    w->hasCancelledAt = true;
    w->cancelledAt = nowEpoch();
    if (!w->acceptedBy.isEmpty()) {
      addNotification(w->acceptedBy, "wish_cancelled", w->id,
                      user->displayName + " a annulé l'envie « " + w->title +
                      " ». Aucune jauge n'a été modifiée.");
    }
    if (!persistOrRollback(previous, "L'annulation n'a pas pu être enregistrée.")) return redirect("/exchanges");
    flashSuccess("L'envie a été annulée. Aucune jauge n'a été modifiée.");
    redirect("/my-wishes");
  });

  server.on("/admin", HTTP_GET, handleAdminPage);
  server.on("/admin/gauges", HTTP_GET, handleAdminPage);

  server.on("/admin/gauges", HTTP_POST, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    String action = server.arg("action");
    String motif = limitedText(server.arg("motif"), 300);
    String error;
    bool ok = false;
    if (action == "adjust") {
      int value = 0;
      if (!parseBoundedInt(server.arg("value"), 0, 100, value)) {
        flashError("La valeur doit être un entier entre 0 et 100.");
        return redirect("/admin/gauges");
      }
      ok = adjustGaugeAsAdmin(user->id, server.arg("gauge"), value, motif, error);
    } else if (action == "settings") {
      int couple = 0, him = 0, her = 0, multiplier = 0, decay = 0;
      if (!parseBoundedInt(server.arg("coupleInitial"), 0, 100, couple) ||
          !parseBoundedInt(server.arg("himInitial"), 0, 100, him) ||
          !parseBoundedInt(server.arg("herInitial"), 0, 100, her) ||
          !parseBoundedInt(server.arg("coupleMultiplier"), 0, MAX_COUPLE_MULTIPLIER, multiplier) ||
          !parseBoundedInt(server.arg("coupleDailyDecay"), 0, 100, decay)) {
        flashError("Toutes les valeurs doivent être des entiers entre 0 et 100.");
        return redirect("/admin/gauges");
      }
      ok = updateGaugeSettingsAsAdmin(user->id, couple, him, her, multiplier, decay, motif, error);
    } else {
      error = "Action administrative inconnue.";
    }
    if (!ok) flashError(error);
    else flashSuccess(action == "settings" ? "Configuration enregistrée et journalisée." : "Jauge ajustée et opération journalisée.");
    redirect("/admin/gauges");
  });

  server.on("/admin/categories", HTTP_POST, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    String action = server.arg("action");
    StoreSnapshot previous = captureStore();
    if (action == "add") {
      String name = limitedText(server.arg("name"), 80);
      if (!name.isEmpty() && !isKnownCategory(name)) g_categories.push_back({name, ""});
    } else if (action == "delete") {
      int index = 0;
      if (parseBoundedInt(server.arg("index"), 0, (int)g_categories.size() - 1, index) && g_categories.size() > 1) {
        g_categories.erase(g_categories.begin() + index);
      }
    }
    if (!persistOrRollback(previous, "La catégorie n'a pas pu être enregistrée.")) return redirect("/admin");
    redirect("/admin");
  });

  server.on("/admin/export", HTTP_GET, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    server.sendHeader("Content-Disposition", "attachment; filename=data.json");
    server.send(200, "application/json", exportStoreJSON());
  });

  server.on("/admin/backup-v1", HTTP_GET, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    String backup = exportV1BackupJSON();
    if (backup.isEmpty()) { server.send(404, "text/plain", "No V1 backup"); return; }
    server.sendHeader("Content-Disposition", "attachment; filename=data_v1_backup.json");
    server.send(200, "application/json", backup);
  });

  server.on("/admin/legacy", HTTP_GET, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    String legacy = exportLegacyJSON();
    if (legacy.isEmpty()) { server.send(404, "text/plain", "No legacy archive"); return; }
    server.sendHeader("Content-Disposition", "attachment; filename=legacy.json");
    server.send(200, "application/json", legacy);
  });

  server.on("/admin/import", HTTP_POST, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    String data = server.arg("data");
    if (data.isEmpty()) data = server.arg("plain");
    Serial.printf("[HTTP] Import admin : data=%u, plain=%u\n", server.arg("data").length(), server.arg("plain").length());
    int importError = data.isEmpty() ? 1 : 0;
    bool ok = !data.isEmpty() && importStoreJSON(data, &importError);
    if (ok) redirect("/admin?import=ok");
    else redirect("/admin?import=failed&code=" + String(importError) + "&len=" + String(data.length()));
  });

  server.on("/admin/reset", HTTP_POST, []() {
    User* user = currentUser();
    if (!isAdmin(user)) { server.send(403, "text/plain", "Forbidden"); return; }
    if (server.arg("confirm") != "yes") {
      flashError("Réinitialisation annulée : confirmation explicite requise.");
      return redirect("/admin");
    }
    StoreSnapshot previous = captureStore();
    String error;
    if (!resetActivityAsAdmin(user->id, server.arg("scope"), error)) {
      restoreStore(previous);
      flashError(error);
      return redirect("/admin");
    }
    flashSuccess("Réinitialisation effectuée et journalisée.");
    redirect("/admin");
  });

  server.onNotFound([]() { server.send(404, "text/html", page404()); });
}

// ---------------------------------------------------------------------------
// Initialisation
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("[BOOT] setup : debut");
  Serial.flush();

  if (!LittleFS.begin(true)) {
    Serial.println("[FS] Montage impossible : formatage explicite...");
    Serial.flush();
    if (LittleFS.format() && LittleFS.begin(true)) Serial.println("[FS] LittleFS formatte et monte");
    else Serial.println("[FS] ERREUR : montage LittleFS impossible !");
  }
  Serial.println("[BOOT] LittleFS pret");
  loadStore();
  applyDailyDecayIfNeeded();
  Serial.println("[BOOT] donnees chargees");
  Serial.flush();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.config(IPAddress(192, 168, 1, 80), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0));
  WiFi.begin(STA_SSID, STA_PASS);
  Serial.print("[WIFI] Connexion a la box '"); Serial.print(STA_SSID); Serial.println("' (15 s max) ...");
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[WIFI] Box connectee, IP reseau local : http://"); Serial.println(WiFi.localIP());
  } else {
    Serial.println("[WIFI] ERREUR : box non joignable, aucun point d'acces de secours");
  }

  neopixelWrite(LED_PIN, 0, 0, 0);
  setupRoutes();
  const char* headers[] = { "Cookie" };
  server.collectHeaders(headers, 1);
  server.begin();
  Serial.println("[HTTP] Serveur pret en mode station (connexion box uniquement)");
  Serial.flush();
}

void loop() {
  server.handleClient();

  static uint32_t lastDecayCheck = 0;
  if (g_clock.hasSynced && millis() - lastDecayCheck >= 60000) {
    lastDecayCheck = millis();
    applyDailyDecayIfNeeded();
  }

  static uint32_t lastCheck = 0;
  static uint32_t lastBreath = 0;
  static bool notifSylvain = false, notifAlice = false;
  static bool sylvainTurn = true;
  static int lastR = -1, lastG = -1, lastB = -1;

  uint32_t now = millis();
  if (now - lastCheck >= 1000) {
    lastCheck = now;
    notifSylvain = countNotifications("Sylvain") > 0 || countUnreadMessages("Sylvain") > 0;
    notifAlice = countNotifications("Alice") > 0 || countUnreadMessages("Alice") > 0;
  }
  if (now - lastBreath >= 10000) {
    lastBreath = now;
    if (notifSylvain && notifAlice) sylvainTurn = !sylvainTurn;
  }
  int r = 0, g = 0, b = 0;
  if (notifSylvain || notifAlice) {
    uint32_t t = now - lastBreath;
    if (t < 1500) {
      float v = sinf((float)t / 1500.0f * 3.1416f);
      if (notifSylvain && (!notifAlice || sylvainTurn)) { r = 0; g = 0; b = (int)(v * 45); }
      else { r = (int)(v * 45); g = (int)(v * 18); b = (int)(v * 32); }
    }
  }
  if (r != lastR || g != lastG || b != lastB) {
    neopixelWrite(LED_PIN, r, g, b);
    lastR = r; lastG = g; lastB = b;
  }

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 10000) {
    lastBeat = millis();
    Serial.print("[LOOP] actif, uptime="); Serial.print(lastBeat / 1000); Serial.println(" s");
  }
}
