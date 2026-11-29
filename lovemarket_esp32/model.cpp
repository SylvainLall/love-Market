#include "model.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <time.h>
#include "mbedtls/sha256.h"

// ---------------------------------------------------------------------------
// Store global
// ---------------------------------------------------------------------------
std::vector<User> g_users;
std::vector<Wish> g_wishes;
std::vector<Notification> g_notifications;
std::vector<Message> g_messages;
std::vector<Category> g_categories;
std::vector<AdminLogEntry> g_adminLog;
GaugeState g_gauges;
GaugeSettings g_gaugeSettings;
ClockState g_clock;
int g_nextWishId = 1;
int g_nextNotificationId = 1;
int g_nextMessageId = 1;
int g_nextAdminLogId = 1;

static const char* DATA_FILE = "/data.json";
static const char* DATA_TMP = "/data.tmp";
static const char* DATA_BAK = "/data.bak";
static const char* LEGACY_FILE = "/legacy.json";
static const char* V0_BACKUP_FILE = "/data_v0_backup.json";
static const char* V1_BACKUP_FILE = "/data_v1_backup.json";
static const char* DATA_RESTORE = "/data.restore.tmp";

StoreSnapshot captureStore() {
  StoreSnapshot s;
  s.users = g_users;
  s.wishes = g_wishes;
  s.notifications = g_notifications;
  s.messages = g_messages;
  s.categories = g_categories;
  s.adminLog = g_adminLog;
  s.gauges = g_gauges;
  s.settings = g_gaugeSettings;
  s.clock = g_clock;
  s.nextWishId = g_nextWishId;
  s.nextNotificationId = g_nextNotificationId;
  s.nextMessageId = g_nextMessageId;
  s.nextAdminLogId = g_nextAdminLogId;
  return s;
}

void restoreStore(const StoreSnapshot& s) {
  g_users = s.users;
  g_wishes = s.wishes;
  g_notifications = s.notifications;
  g_messages = s.messages;
  g_categories = s.categories;
  g_adminLog = s.adminLog;
  g_gauges = s.gauges;
  g_gaugeSettings = s.settings;
  g_clock = s.clock;
  g_nextWishId = s.nextWishId;
  g_nextNotificationId = s.nextNotificationId;
  g_nextMessageId = s.nextMessageId;
  g_nextAdminLogId = s.nextAdminLogId;
}

static StoreSnapshot g_persistedStore;
static bool g_hasPersistedStore = false;

static void rememberPersistedStore() {
  g_persistedStore = captureStore();
  g_hasPersistedStore = true;
}

// ---------------------------------------------------------------------------
// Temps : horloge synchronisée par le navigateur, puis avancée par uptime
// ---------------------------------------------------------------------------
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

static bool validCivilDate(int y, int m, int d) {
  static const int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (y < 1970 || y > 2100 || m < 1 || m > 12 || d < 1) return false;
  int maximum = monthDays[m - 1];
  if (m == 2 && (y % 4 == 0) && (y % 100 != 0 || y % 400 == 0)) maximum = 29;
  return d <= maximum;
}

static time_t utcEpochFromCivil(int y, int m, int d, int h = 0, int mi = 0, int s = 0) {
  if (!validCivilDate(y, m, d) || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59) return 0;
  return (time_t)(daysFromCivil(y, m, d) * 86400 + h * 3600 + mi * 60 + s);
}

static time_t parseBuildEpoch() {
  const char* months[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
  char mon[4] = {0}; int day = 1, year = 2026, hour = 0, minute = 0, sec = 0;
  sscanf(__DATE__, "%3s %d %d", mon, &day, &year);
  sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &sec);
  int month = 0;
  for (int i = 0; i < 12; i++) if (strcmp(mon, months[i]) == 0) { month = i + 1; break; }
  return utcEpochFromCivil(year, month, day, hour, minute, sec);
}

time_t nowEpoch() {
  if (g_clock.hasSynced) {
    return g_clock.baseEpoch + (time_t)((millis() - g_clock.baseMillis) / 1000);
  }
  static time_t bootEpoch = parseBuildEpoch();
  static uint32_t bootMillis = millis();
  return bootEpoch + (time_t)((millis() - bootMillis) / 1000);
}

static time_t localEpoch(time_t t) {
  return t + (time_t)g_clock.utcOffsetMinutes * 60;
}

String formatDateTimeFR(time_t t, bool withSeconds) {
  struct tm lt;
  time_t shifted = g_clock.hasSynced ? localEpoch(t) : t;
  gmtime_r(&shifted, &lt);
  char buf[32];
  if (withSeconds) snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d:%02d",
                            lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900,
                            lt.tm_hour, lt.tm_min, lt.tm_sec);
  else snprintf(buf, sizeof(buf), "%02d/%02d/%04d %02d:%02d",
                lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900,
                lt.tm_hour, lt.tm_min);
  return String(buf);
}

String toISO8601(time_t t) {
  struct tm lt;
  gmtime_r(&t, &lt);
  char buf[40];
  strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S.000Z", &lt);
  return String(buf);
}

time_t parseISO8601(const String& iso) {
  int y = 1970, mo = 1, d = 1, h = 0, mi = 0, s = 0, consumed = 0;
  if (sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d%n", &y, &mo, &d, &h, &mi, &s, &consumed) != 6) return 0;
  String suffix = iso.substring(consumed);
  if (!suffix.isEmpty() && suffix != "Z" && suffix != ".000Z") return 0;
  return utcEpochFromCivil(y, mo, d, h, mi, s);
}

static int64_t localDayNumber(time_t t) {
  struct tm lt;
  time_t shifted = g_clock.hasSynced ? localEpoch(t) : t;
  gmtime_r(&shifted, &lt);
  return daysFromCivil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

String currentLocalDate() {
  struct tm lt;
  time_t shifted = g_clock.hasSynced ? localEpoch(nowEpoch()) : nowEpoch();
  gmtime_r(&shifted, &lt);
  char buf[16];
  strftime(buf, sizeof(buf), "%Y-%m-%d", &lt);
  return String(buf);
}

static bool parseLocalDate(const String& key, int64_t& day) {
  int y = 0, m = 0, d = 0, consumed = 0;
  if (sscanf(key.c_str(), "%d-%d-%d%n", &y, &m, &d, &consumed) != 3 || consumed != key.length()) return false;
  if (!validCivilDate(y, m, d)) return false;
  day = daysFromCivil(y, m, d);
  return true;
}

bool syncClockFromClient(time_t epoch, int utcOffsetMinutes) {
  if (epoch < (time_t)946684800 || epoch > (time_t)4102444800) return false;
  if (utcOffsetMinutes < -840) utcOffsetMinutes = -840;
  if (utcOffsetMinutes > 840) utcOffsetMinutes = 840;
  ClockState previous = g_clock;
  g_clock.hasSynced = true;
  g_clock.baseEpoch = epoch;
  g_clock.baseMillis = millis();
  g_clock.utcOffsetMinutes = utcOffsetMinutes;
  if (!g_clock.hasLastDecayDate || g_clock.lastDecayDate.isEmpty()) {
    g_clock.hasLastDecayDate = true;
    g_clock.lastDecayDate = currentLocalDate();
  }
  if (!saveStore()) {
    g_clock = previous;
    return false;
  }
  return true;
}

bool applyDailyDecayIfNeeded() {
  if (!g_clock.hasSynced) return false;
  String today = currentLocalDate();
  if (!g_clock.hasLastDecayDate || g_clock.lastDecayDate.isEmpty()) {
    String previous = g_clock.lastDecayDate;
    bool previousHas = g_clock.hasLastDecayDate;
    g_clock.hasLastDecayDate = true;
    g_clock.lastDecayDate = today;
    if (!saveStore()) {
      g_clock.hasLastDecayDate = previousHas;
      g_clock.lastDecayDate = previous;
      return false;
    }
    Serial.println("[GAUGES] Date de decroissance initialisee");
    return true;
  }

  int64_t lastDay = 0;
  if (!parseLocalDate(g_clock.lastDecayDate, lastDay)) {
    g_clock.lastDecayDate = today;
    return saveStore();
  }
  int64_t elapsed = localDayNumber(nowEpoch()) - lastDay;
  if (elapsed <= 0) return false;
  if (elapsed > 36500) elapsed = 36500;

  int previous = g_gauges.couple;
  int64_t total = (int64_t)g_gaugeSettings.coupleDailyDecay * elapsed;
  if (total > previous) total = previous;
  if (total <= 0) {
    if (g_clock.lastDecayDate != today) {
      String previousDate = g_clock.lastDecayDate;
      g_clock.lastDecayDate = today;
      if (!saveStore()) { g_clock.lastDecayDate = previousDate; return false; }
    }
    return false;
  }

  String previousDate = g_clock.lastDecayDate;
  g_gauges.couple = previous - (int)total;
  g_clock.lastDecayDate = today;
  if (!saveStore()) {
    g_gauges.couple = previous;
    g_clock.lastDecayDate = previousDate;
    return false;
  }
  Serial.printf("[GAUGES] Decroissance Couple : -%d sur %lld jour(s)\n", (int)total, (long long)elapsed);
  return true;
}

// ---------------------------------------------------------------------------
// Mots de passe : SHA-256 + sel (jamais de mot de passe en clair dans data.json)
// ---------------------------------------------------------------------------
String sha256Hex(const String& data) {
  unsigned char out[32];
  mbedtls_sha256((const unsigned char*)data.c_str(), data.length(), out, 0);
  static const char hex[] = "0123456789abcdef";
  String s;
  s.reserve(64);
  for (int i = 0; i < 32; i++) {
    s += hex[(out[i] >> 4) & 0xF];
    s += hex[out[i] & 0xF];
  }
  return s;
}

String hashPassword(const String& salt, const String& password) {
  return salt + "$" + sha256Hex(salt + password);
}

static String randomSalt() {
  static const char hex[] = "0123456789abcdef";
  String s;
  s.reserve(32);
  for (int i = 0; i < 16; i++) {
    s += hex[(int)random(16)];
    s += hex[(int)random(16)];
  }
  return s;
}

bool verifyPassword(User& u, const String& password) {
  int dollar = u.passwordHash.indexOf('$');
  if (dollar <= 0) return false;
  String salt = u.passwordHash.substring(0, dollar);
  return hashPassword(salt, password) == u.passwordHash;
}

// Mots de passe fixés (choix utilisateur), réappliqués comme en V1.
static const char* FIXED_PASS_ALICE = "Poupoune";
static const char* FIXED_PASS_SYLVAIN = "31051989";

void applyFixedPasswords() {
  for (auto& u : g_users) {
    const char* pass = nullptr;
    if (u.id == "Alice")   pass = FIXED_PASS_ALICE;
    if (u.id == "Sylvain") pass = FIXED_PASS_SYLVAIN;
    if (!pass || !u.passwordHash.isEmpty()) continue;
    String salt;
    int dollar = u.passwordHash.indexOf('$');
    if (dollar > 0) salt = u.passwordHash.substring(0, dollar);
    else            salt = randomSalt();
    u.passwordHash = hashPassword(salt, String(pass));
  }
}

// ---------------------------------------------------------------------------
// Données par défaut (store V2 vierge)
// ---------------------------------------------------------------------------
static void setDefaultCategories(std::vector<Category>& categories) {
  categories.clear();
  categories.push_back({"Romantisme",             ""});
  categories.push_back({"Moments à deux",          ""});
  categories.push_back({"Surprises et sorties",    ""});
  categories.push_back({"Détente et évasion",      ""});
  categories.push_back({"Intimité et complicité",  ""});
  categories.push_back({"Loisirs et passions",     ""});
}

static void loadDefaultStore() {
  g_users.clear();
  g_users.push_back({"Alice",   "", "user",  "Alice",   false, 0});
  g_users.push_back({"Sylvain", "", "admin", "Sylvain", false, 0});
  g_wishes.clear();
  g_notifications.clear();
  g_messages.clear();
  g_adminLog.clear();
  setDefaultCategories(g_categories);
  g_gauges = GaugeState();
  g_gaugeSettings = GaugeSettings();
  g_clock = ClockState();
  g_nextWishId = 1;
  g_nextNotificationId = 1;
  g_nextMessageId = 1;
  g_nextAdminLogId = 1;
}

// ---------------------------------------------------------------------------
// Lecture du JSON (V2, avec compatibilité de migration V1)
// ---------------------------------------------------------------------------
static String strOr(const JsonVariant& v, const char* def = "") {
  if (v.isNull()) return String(def);
  return String(v.as<const char*>());
}

static bool jsonTime(const JsonVariant& v, time_t& out) {
  if (v.isNull()) return false;
  if (v.is<const char*>()) out = parseISO8601(v.as<String>());
  else if (v.is<int>()) out = (time_t)v.as<int>();
  else if (v.is<long>()) out = (time_t)v.as<long>();
  else return false;
  return out > (time_t)0;
}

static int clampGauge(int value) {
  if (value < 0) return 0;
  if (value > 100) return 100;
  return value;
}

static int clampPoints(int value) {
  if (value < 1) return 1;
  if (value > MAX_WISH_POINTS) return MAX_WISH_POINTS;
  return value;
}

static bool jsonIntInRange(const JsonVariant& v, int minimum, int maximum, int& out) {
  if (!v.is<int>()) return false;
  int value = v.as<int>();
  if (value < minimum || value > maximum) return false;
  out = value;
  return true;
}

static bool validOptionalTime(const JsonVariant& v) {
  if (v.isNull()) return true;
  time_t value = 0;
  return jsonTime(v, value);
}

static bool addUniqueValue(std::vector<String>& values, const String& value) {
  if (value.isEmpty() || value.length() > 256) return false;
  for (const String& existing : values) if (existing == value) return false;
  values.push_back(value);
  return true;
}

static bool addUniqueId(std::vector<String>& ids, const String& id) {
  if (id.isEmpty() || id.length() > 32 || id.toInt() <= 0) return false;
  return addUniqueValue(ids, id);
}

static bool validateV2Store(JsonDocument& doc) {
  if (!doc.is<JsonObject>()) return false;
  int schema = 0;
  if (!jsonIntInRange(doc["schemaVersion"], 2, 2, schema)) return false;
  if (!doc["users"].is<JsonArray>() || !doc["wishes"].is<JsonArray>()) return false;
  if (doc["users"].as<JsonArray>().size() == 0) return false;
  for (const char* retired : {"creditTransactions", "relationshipLevels", "proposals",
                             "nextTransactionId", "nextProposalId"}) {
    if (!doc[retired].isNull()) return false;
  }

  std::vector<String> userIds;
  bool hasAlice = false, hasSylvain = false, hasAdmin = false;
  for (JsonObject o : doc["users"].as<JsonArray>()) {
    User u;
    u.id = strOr(o["id"]);
    u.passwordHash = strOr(o["passwordHash"]);
    u.role = strOr(o["role"]);
    if (!addUniqueValue(userIds, u.id) || u.passwordHash.isEmpty() ||
        u.passwordHash.indexOf('$') <= 0 || (u.role != "admin" && u.role != "user")) return false;
    String display = strOr(o["displayName"], u.id.c_str());
    if (display.isEmpty() || display.length() > 80) return false;
    if (!validOptionalTime(o["lastSeenAt"])) return false;
    if (!o["credits"].isNull()) return false;
    if (u.id == "Alice") hasAlice = true;
    if (u.id == "Sylvain") { hasSylvain = true; hasAdmin = hasAdmin || u.role == "admin"; }
    hasAdmin = hasAdmin || u.role == "admin";
  }
  if (!hasAlice || !hasSylvain || !hasAdmin) return false;

  std::vector<String> wishIds;
  for (JsonObject o : doc["wishes"].as<JsonArray>()) {
    String id = strOr(o["id"]);
    String userId = strOr(o["userId"]);
    String title = strOr(o["title"]);
    String status = strOr(o["status"]);
    String acceptedBy = strOr(o["acceptedBy"]);
    int points = 0;
    if (!addUniqueId(wishIds, id) || !std::count(userIds.begin(), userIds.end(), userId) ||
        title.isEmpty() || title.length() > 200 ||
        strOr(o["description"]).length() > 2000 || strOr(o["category"]).length() > 80 ||
        strOr(o["desiredDate"]).length() > 100 || strOr(o["memoryComment"]).length() > 1000 ||
        !jsonIntInRange(o["points"], 1, MAX_WISH_POINTS, points) || !o["credits"].isNull() ||
        (!o["deleteOnCompletion"].isNull() && !o["deleteOnCompletion"].is<bool>())) return false;
    if (status != "open" && status != "accepted" && status != "completed" && status != "cancelled") return false;
    if (!acceptedBy.isEmpty() && (!std::count(userIds.begin(), userIds.end(), acceptedBy) || acceptedBy == userId)) return false;
    if ((status == "accepted" || status == "completed") && acceptedBy.isEmpty()) return false;
    if (status == "open" && !acceptedBy.isEmpty()) return false;
    for (const char* field : {"createdAt", "acceptedAt", "completedAt", "cancelledAt"}) {
      if (!validOptionalTime(o[field])) return false;
    }
    if (o["readBy"].is<JsonArray>()) {
      std::vector<String> readers;
      for (JsonVariant r : o["readBy"].as<JsonArray>()) {
        String reader = r.as<String>();
        if (!std::count(userIds.begin(), userIds.end(), reader) ||
            !addUniqueValue(readers, reader)) return false;
      }
    } else if (!o["readBy"].isNull()) return false;

    bool legacy = o["legacyV1"] | false;
    if (legacy && !o["gaugeMovement"].isNull()) return false;
    if (status == "completed" && !legacy) {
      if (!o["gaugeMovement"].is<JsonObject>()) return false;
      JsonObject m = o["gaugeMovement"].as<JsonObject>();
      int requested = 0, exchanged = 0, him = 0, her = 0, couple = 0;
      int multiplier = DEFAULT_COUPLE_MULTIPLIER;
      if (!jsonIntInRange(m["requestedPoints"], 1, MAX_WISH_POINTS, requested) || requested != points ||
          !jsonIntInRange(m["exchangedPoints"], 0, MAX_WISH_POINTS, exchanged) || exchanged > requested ||
          !jsonIntInRange(m["himDelta"], -100, 100, him) ||
          !jsonIntInRange(m["herDelta"], -100, 100, her) ||
          !jsonIntInRange(m["coupleDelta"], 0, 100, couple) ||
          (!m["coupleMultiplier"].isNull() &&
           !jsonIntInRange(m["coupleMultiplier"], 0, MAX_COUPLE_MULTIPLIER, multiplier)) ||
          him + her != 0 || abs(him) != exchanged ||
          couple > exchanged * multiplier) return false;
      bool makerIsSylvain = acceptedBy == "Sylvain";
      if ((makerIsSylvain && him != exchanged) || (!makerIsSylvain && her != exchanged)) return false;
    } else if (!o["gaugeMovement"].isNull()) return false;
  }

  if (!doc["gauges"].is<JsonObject>() || !doc["gaugeSettings"].is<JsonObject>()) return false;
  JsonObject gauges = doc["gauges"].as<JsonObject>();
  int value = 0;
  for (const char* key : {"couple", "him", "her"}) {
    if (!jsonIntInRange(gauges[key], 0, 100, value)) return false;
  }
  JsonObject settings = doc["gaugeSettings"].as<JsonObject>();
  if (!settings["initial"].is<JsonObject>()) return false;
  JsonObject initial = settings["initial"].as<JsonObject>();
  for (const char* key : {"couple", "him", "her"}) {
    if (!jsonIntInRange(initial[key], 0, 100, value)) return false;
  }
  if (!jsonIntInRange(settings["coupleDailyDecay"], 0, 100, value)) return false;
  if (!settings["coupleMultiplier"].isNull() &&
      !jsonIntInRange(settings["coupleMultiplier"], 0, MAX_COUPLE_MULTIPLIER, value)) return false;

  if (!doc["clock"].isNull()) {
    if (!doc["clock"].is<JsonObject>() || !(doc["clock"]["hasSynced"] | false)) return false;
    JsonObject clock = doc["clock"].as<JsonObject>();
    time_t epoch = 0;
    JsonVariant persisted = clock["epoch"];
    if (persisted.isNull()) persisted = clock["baseEpoch"];
    if (!jsonTime(persisted, epoch) || epoch < (time_t)946684800 || epoch > (time_t)4102444800) return false;
    int offset = 0;
    if (!jsonIntInRange(clock["utcOffsetMinutes"], -840, 840, offset)) return false;
  }
  if (!doc["lastDecayDate"].isNull()) {
    int64_t day = 0;
    if (!parseLocalDate(strOr(doc["lastDecayDate"]), day)) return false;
  }

  if (!doc["notifications"].isNull()) {
    if (!doc["notifications"].is<JsonArray>()) return false;
    std::vector<String> ids;
    for (JsonObject o : doc["notifications"].as<JsonArray>()) {
      String id = strOr(o["id"]);
      String userId = strOr(o["userId"]);
      String wishId = strOr(o["wishId"]);
      if (!addUniqueId(ids, id) || !std::count(userIds.begin(), userIds.end(), userId) ||
          strOr(o["type"]).isEmpty() || strOr(o["message"]).isEmpty() ||
          (!wishId.isEmpty() && !std::count(wishIds.begin(), wishIds.end(), wishId)) ||
          !validOptionalTime(o["createdAt"]) || !validOptionalTime(o["readAt"])) return false;
    }
  }
  if (!doc["messages"].isNull()) {
    if (!doc["messages"].is<JsonArray>() || doc["messages"].as<JsonArray>().size() > 200) return false;
    std::vector<String> ids;
    for (JsonObject o : doc["messages"].as<JsonArray>()) {
      String from = strOr(o["from"]), to = strOr(o["to"]);
      if (!addUniqueId(ids, strOr(o["id"])) ||
          !std::count(userIds.begin(), userIds.end(), from) ||
          !std::count(userIds.begin(), userIds.end(), to) || from == to ||
          strOr(o["text"]).isEmpty() || strOr(o["text"]).length() > 500 ||
          !validOptionalTime(o["createdAt"]) || !validOptionalTime(o["readAt"])) return false;
    }
  }
  if (!doc["categories"].isNull()) {
    if (!doc["categories"].is<JsonArray>()) return false;
    std::vector<String> names;
    for (JsonObject o : doc["categories"].as<JsonArray>()) {
      String name = strOr(o["name"]);
      if (name.isEmpty() || name.length() > 80 ||
          !addUniqueValue(names, name)) return false;
    }
  }
  if (!doc["adminLog"].isNull()) {
    if (!doc["adminLog"].is<JsonArray>()) return false;
    std::vector<String> ids;
    for (JsonObject o : doc["adminLog"].as<JsonArray>()) {
      if (!addUniqueId(ids, strOr(o["id"])) ||
          !std::count(userIds.begin(), userIds.end(), strOr(o["adminId"])) ||
          strOr(o["action"]).isEmpty() || strOr(o["action"]).length() > 80 ||
          strOr(o["gauge"]).isEmpty() || strOr(o["gauge"]).length() > 32 ||
          strOr(o["motif"]).isEmpty() || strOr(o["motif"]).length() > 300 ||
          !jsonIntInRange(o["before"], 0, 100, value) ||
          !jsonIntInRange(o["after"], 0, 100, value) ||
          !validOptionalTime(o["createdAt"])) return false;
    }
  }
  for (const char* field : {"nextWishId", "nextNotificationId", "nextMessageId", "nextAdminLogId"}) {
    if (!doc[field].isNull() && !jsonIntInRange(doc[field], 1, 2147483647, value)) return false;
  }
  return true;
}

static void applyStoreFromJson(JsonDocument& doc) {
  std::vector<User> users;
  std::vector<Wish> wishes;
  std::vector<Notification> notifications;
  std::vector<Message> messages;
  std::vector<Category> categories;
  std::vector<AdminLogEntry> adminLog;
  GaugeState gauges;
  GaugeSettings settings;
  ClockState clock;

  if (doc["users"].is<JsonArray>()) {
    for (JsonObject o : doc["users"].as<JsonArray>()) {
      User u;
      u.id = strOr(o["id"]);
      u.passwordHash = strOr(o["passwordHash"]);
      u.role = strOr(o["role"]);
      u.displayName = strOr(o["displayName"], u.id.c_str());
      u.hasLastSeenAt = jsonTime(o["lastSeenAt"], u.lastSeenAt);
      users.push_back(u);
    }
  }

  if (doc["wishes"].is<JsonArray>()) {
    for (JsonObject o : doc["wishes"].as<JsonArray>()) {
      Wish w;
      w.id = strOr(o["id"]);
      w.userId = strOr(o["userId"]);
      w.title = strOr(o["title"]);
      w.description = strOr(o["description"]);
      w.category = strOr(o["category"]);
      int points = 1;
      if (o["points"].is<int>()) points = o["points"] | 0;
      else if (o["credits"].is<int>()) points = o["credits"] | 0;
      w.points = clampPoints(points);
      w.photo = strOr(o["photo"]);
      w.desiredDate = strOr(o["desiredDate"]);
      w.status = strOr(o["status"], "open");
      w.acceptedBy = strOr(o["acceptedBy"]);
      w.memoryComment = strOr(o["memoryComment"]);
      w.icon = strOr(o["icon"]);
      w.deleteOnCompletion = o["deleteOnCompletion"] | false;
      w.legacyV1 = o["legacyV1"] | false;
      if (o["gaugeMovement"].is<JsonObject>()) {
        JsonObject m = o["gaugeMovement"].as<JsonObject>();
        w.hasGaugeMovement = true;
        w.movement.requestedPoints = m["requestedPoints"] | 0;
        w.movement.exchangedPoints = m["exchangedPoints"] | 0;
        w.movement.himDelta = m["himDelta"] | 0;
        w.movement.herDelta = m["herDelta"] | 0;
        w.movement.coupleMultiplier = m["coupleMultiplier"] | DEFAULT_COUPLE_MULTIPLIER;
        w.movement.coupleDelta = m["coupleDelta"] | 0;
      }
      w.hasCreatedAt = jsonTime(o["createdAt"], w.createdAt);
      w.hasAcceptedAt = jsonTime(o["acceptedAt"], w.acceptedAt);
      w.hasCompletedAt = jsonTime(o["completedAt"], w.completedAt);
      w.hasCancelledAt = jsonTime(o["cancelledAt"], w.cancelledAt);
      if (o["readBy"].is<JsonArray>()) {
        for (JsonVariant r : o["readBy"].as<JsonArray>()) w.readBy.push_back(r.as<String>());
      }
      wishes.push_back(w);
    }
  }

  if (doc["notifications"].is<JsonArray>()) {
    for (JsonObject o : doc["notifications"].as<JsonArray>()) {
      Notification n;
      n.id = strOr(o["id"]);
      n.userId = strOr(o["userId"]);
      n.type = strOr(o["type"]);
      n.wishId = strOr(o["wishId"]);
      n.message = strOr(o["message"]);
      n.hasCreatedAt = jsonTime(o["createdAt"], n.createdAt);
      n.hasReadAt = jsonTime(o["readAt"], n.readAt);
      notifications.push_back(n);
    }
  }

  if (doc["messages"].is<JsonArray>()) {
    for (JsonObject o : doc["messages"].as<JsonArray>()) {
      Message m;
      m.id = strOr(o["id"]);
      m.fromId = strOr(o["from"]);
      m.toId = strOr(o["to"]);
      m.text = strOr(o["text"]);
      m.hasCreatedAt = jsonTime(o["createdAt"], m.createdAt);
      m.hasReadAt = jsonTime(o["readAt"], m.readAt);
      messages.push_back(m);
    }
  }

  if (doc["categories"].is<JsonArray>()) {
    for (JsonObject o : doc["categories"].as<JsonArray>()) {
      Category c;
      c.name = strOr(o["name"]);
      c.icon = strOr(o["icon"]);
      if (!c.name.isEmpty()) categories.push_back(c);
    }
  }

  if (doc["adminLog"].is<JsonArray>()) {
    for (JsonObject o : doc["adminLog"].as<JsonArray>()) {
      AdminLogEntry e;
      e.id = strOr(o["id"]);
      e.adminId = strOr(o["adminId"]);
      e.action = strOr(o["action"]);
      e.gauge = strOr(o["gauge"]);
      e.before = o["before"] | 0;
      e.after = o["after"] | 0;
      e.motif = strOr(o["motif"]);
      e.hasCreatedAt = jsonTime(o["createdAt"], e.createdAt);
      adminLog.push_back(e);
    }
  }

  if (doc["gauges"].is<JsonObject>()) {
    JsonObject g = doc["gauges"].as<JsonObject>();
    gauges.couple = clampGauge(g["couple"] | gauges.couple);
    gauges.him = clampGauge(g["him"] | gauges.him);
    gauges.her = clampGauge(g["her"] | gauges.her);
  }
  if (doc["gaugeSettings"].is<JsonObject>()) {
    JsonObject s = doc["gaugeSettings"].as<JsonObject>();
    if (s["initial"].is<JsonObject>()) {
      JsonObject i = s["initial"].as<JsonObject>();
      settings.initial.couple = clampGauge(i["couple"] | settings.initial.couple);
      settings.initial.him = clampGauge(i["him"] | settings.initial.him);
      settings.initial.her = clampGauge(i["her"] | settings.initial.her);
    }
    settings.coupleMultiplier = clampGauge(s["coupleMultiplier"] | settings.coupleMultiplier);
    settings.coupleDailyDecay = clampGauge(s["coupleDailyDecay"] | settings.coupleDailyDecay);
  }
  if (doc["clock"].is<JsonObject>()) {
    JsonObject c = doc["clock"].as<JsonObject>();
    clock.hasSynced = c["hasSynced"] | false;
    time_t base = 0;
    JsonVariant persistedEpoch = c["epoch"];
    if (persistedEpoch.isNull()) persistedEpoch = c["baseEpoch"];
    if (jsonTime(persistedEpoch, base) && base >= (time_t)946684800) {
      clock.baseEpoch = base;
    } else {
      clock.hasSynced = false;
    }
    clock.utcOffsetMinutes = c["utcOffsetMinutes"] | 0;
    if (clock.utcOffsetMinutes < -840) clock.utcOffsetMinutes = -840;
    if (clock.utcOffsetMinutes > 840) clock.utcOffsetMinutes = 840;
    clock.baseMillis = millis();
  }
  clock.hasLastDecayDate = !strOr(doc["lastDecayDate"]).isEmpty();
  clock.lastDecayDate = strOr(doc["lastDecayDate"]);

  if (users.empty()) {
    users.push_back({"Alice",   "", "user",  "Alice",   false, 0});
    users.push_back({"Sylvain", "", "admin", "Sylvain", false, 0});
  }
  if (categories.empty()) setDefaultCategories(categories);

  g_users = users;
  g_wishes = wishes;
  g_notifications = notifications;
  g_messages = messages;
  g_categories = categories;
  g_adminLog = adminLog;
  g_gauges = gauges;
  g_gaugeSettings = settings;
  g_clock = clock;

  int maxWish = 0, maxNotification = 0, maxMessage = 0, maxLog = 0;
  for (auto& w : g_wishes) maxWish = max(maxWish, (int)w.id.toInt());
  for (auto& n : g_notifications) maxNotification = max(maxNotification, (int)n.id.toInt());
  for (auto& m : g_messages) maxMessage = max(maxMessage, (int)m.id.toInt());
  for (auto& e : g_adminLog) maxLog = max(maxLog, (int)e.id.toInt());
  g_nextWishId = max(doc["nextWishId"] | 1, maxWish + 1);
  g_nextNotificationId = max(doc["nextNotificationId"] | 1, maxNotification + 1);
  g_nextMessageId = max(doc["nextMessageId"] | 1, maxMessage + 1);
  g_nextAdminLogId = max(doc["nextAdminLogId"] | 1, maxLog + 1);
  applyFixedPasswords();
}

// ---------------------------------------------------------------------------
// Migrations V0 -> V2 et V1 -> V2
// ---------------------------------------------------------------------------
static bool writeRawBackup(const char* path, const String& raw) {
  if (LittleFS.exists(path)) {
    File existing = LittleFS.open(path, "r");
    if (!existing) return false;
    bool valid = existing.size() > 2;
    existing.close();
    return valid;
  }
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  size_t written = f.print(raw);
  f.close();
  if (written != raw.length()) return false;
  File check = LittleFS.open(path, "r");
  if (!check) return false;
  bool identical = check.readString() == raw;
  check.close();
  return identical;
}

static void migrateV0(const String& raw, JsonDocument& doc) {
  Serial.println("[DATA] Format V0 detecte : migration vers V2");
  writeRawBackup(V0_BACKUP_FILE, raw);

  JsonDocument legacy;
  JsonObject lo = legacy.to<JsonObject>();
  lo["migratedAt"] = toISO8601(nowEpoch());
  if (doc["services"].is<JsonArray>())          lo["services"].set(doc["services"]);
  if (doc["offers"].is<JsonArray>())            lo["offers"].set(doc["offers"]);
  if (doc["giftVouchers"].is<JsonArray>())      lo["giftVouchers"].set(doc["giftVouchers"]);
  if (doc["specialEvents"].is<JsonArray>())     lo["specialEvents"].set(doc["specialEvents"]);
  if (doc["relationshipLevels"].is<JsonArray>()) lo["relationshipLevels"].set(doc["relationshipLevels"]);
  File lf = LittleFS.open(LEGACY_FILE, "w");
  if (lf) { serializeJson(legacy, lf); lf.close(); }

  loadDefaultStore();
  if (doc["users"].is<JsonArray>()) {
    std::vector<User> users;
    for (JsonObject o : doc["users"].as<JsonArray>()) {
      User u;
      u.id = strOr(o["id"]);
      u.displayName = strOr(o["displayName"], u.id.c_str());
      u.role = strOr(o["role"], "user");
      u.passwordHash = strOr(o["passwordHash"]);
      u.hasLastSeenAt = jsonTime(o["lastSeenAt"], u.lastSeenAt);
      users.push_back(u);
    }
    if (!users.empty()) g_users = users;
  }
  applyFixedPasswords();
  saveStore();
  Serial.println("[DATA] Migration V0 -> V2 terminee");
}

static bool migrateV1Document(const String& raw, JsonDocument& source, JsonDocument& out) {
  out.set(source);
  if (out["users"].is<JsonArray>()) {
    for (JsonObject o : out["users"].as<JsonArray>()) o.remove("credits");
  }
  if (out["wishes"].is<JsonArray>()) {
    for (JsonObject o : out["wishes"].as<JsonArray>()) {
      int oldPoints = o["points"].is<int>() ? o["points"] | 0 : o["credits"] | 1;
      o["points"] = clampPoints(oldPoints);
      o.remove("credits");
      o.remove("mystery");
      o.remove("realizationReportedAt");
      if (strOr(o["status"]) == "completed") {
        o["legacyV1"] = true;
        o.remove("gaugeMovement");
      }
    }
  }
  out.remove("creditTransactions");
  out.remove("relationshipLevels");
  out.remove("proposals");
  out.remove("nextTransactionId");
  out.remove("nextProposalId");
  out.remove("clock");
  out.remove("lastDecayDate");

  JsonObject gauges = out["gauges"].to<JsonObject>();
  gauges["couple"] = 0;
  gauges["him"] = 25;
  gauges["her"] = 25;
  JsonObject settings = out["gaugeSettings"].to<JsonObject>();
  JsonObject initial = settings["initial"].to<JsonObject>();
  initial["couple"] = 0;
  initial["him"] = 25;
  initial["her"] = 25;
  settings["coupleMultiplier"] = DEFAULT_COUPLE_MULTIPLIER;
  settings["coupleDailyDecay"] = 1;
  out["adminLog"].to<JsonArray>();
  out["nextAdminLogId"] = 1;
  out["schemaVersion"] = 2;
  if (!validateV2Store(out)) {
    Serial.println("[DATA] ERREUR : donnees V1 incoherentes, migration annulee");
    return false;
  }
  if (!writeRawBackup(V1_BACKUP_FILE, raw)) {
    Serial.println("[DATA] ERREUR : sauvegarde V1 impossible, migration annulee");
    return false;
  }
  return true;
}

static bool restoreFromBak() {
  if (!LittleFS.exists(DATA_BAK)) return false;
  Serial.println("[DATA] Restauration depuis /data.bak");
  File source = LittleFS.open(DATA_BAK, "r");
  if (!source) return false;
  String raw = source.readString();
  source.close();
  LittleFS.remove(DATA_RESTORE);
  File target = LittleFS.open(DATA_RESTORE, "w");
  if (!target) return false;
  size_t written = target.print(raw);
  target.close();
  if (written != raw.length()) { LittleFS.remove(DATA_RESTORE); return false; }
  LittleFS.remove(DATA_FILE);
  if (!LittleFS.rename(DATA_RESTORE, DATA_FILE)) return false;
  return LittleFS.exists(DATA_BAK);
}

void loadStore() {
  loadDefaultStore();
  applyFixedPasswords();
  rememberPersistedStore();
  for (int attempt = 0; attempt < 2; attempt++) {
    if (!LittleFS.exists(DATA_FILE)) {
      if (attempt == 0 && restoreFromBak()) continue;
      Serial.println("[DATA] data.json absent : donnees par defaut");
      rememberPersistedStore();
      return;
    }
    File f = LittleFS.open(DATA_FILE, "r");
    if (!f) { Serial.println("[DATA] ERREUR : ouverture data.json impossible"); rememberPersistedStore(); return; }
    String raw = f.readString();
    f.close();
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, raw);
    if (err) {
      Serial.printf("[DATA] Erreur JSON (%s)\n", err.c_str());
      if (attempt == 0 && restoreFromBak()) continue;
      Serial.println("[DATA] data.json illisible : donnees par defaut");
      rememberPersistedStore();
      return;
    }
    bool isV0 = (doc["services"].is<JsonArray>() || doc["offers"].is<JsonArray>())
                && !doc["wishes"].is<JsonArray>();
    if (isV0) { migrateV0(raw, doc); return; }

    int schema = doc["schemaVersion"] | 1;
    if (schema > 2) {
      Serial.println("[DATA] ERREUR : schema V2 inconnu");
      if (attempt == 0 && restoreFromBak()) continue;
      rememberPersistedStore();
      return;
    }
    if (schema < 2 || !doc["gauges"].is<JsonObject>()) {
      JsonDocument migrated;
      if (!migrateV1Document(raw, doc, migrated)) {
        if (attempt == 0 && restoreFromBak()) continue;
        rememberPersistedStore();
        return;
      }
      applyStoreFromJson(migrated);
      if (!saveStore()) Serial.println("[DATA] ERREUR : ecriture V2 apres migration");
      else Serial.println("[DATA] Migration V1 -> V2 terminee");
      return;
    }
    if (!validateV2Store(doc)) {
      Serial.println("[DATA] ERREUR : validation du store V2 echouee");
      if (attempt == 0 && restoreFromBak()) continue;
      rememberPersistedStore();
      return;
    }
    applyStoreFromJson(doc);
    rememberPersistedStore();
    Serial.println("[DATA] data.json V2 charge");
    return;
  }
}

// ---------------------------------------------------------------------------
// Sérialisation V2 (sauvegarde + export admin)
// ---------------------------------------------------------------------------
static void addOptStr(JsonObject& o, const char* key, const String& v) {
  if (!v.isEmpty()) o[key] = v;
}

void saveStoreTo(JsonDocument& doc) {
  JsonObject root = doc.to<JsonObject>();

  JsonArray users = root["users"].to<JsonArray>();
  for (auto& u : g_users) {
    JsonObject o = users.add<JsonObject>();
    o["id"] = u.id;
    o["passwordHash"] = u.passwordHash;
    o["role"] = u.role;
    o["displayName"] = u.displayName;
    if (u.hasLastSeenAt) o["lastSeenAt"] = toISO8601(u.lastSeenAt);
  }

  JsonArray wishes = root["wishes"].to<JsonArray>();
  for (auto& w : g_wishes) {
    JsonObject o = wishes.add<JsonObject>();
    o["id"] = w.id;
    o["userId"] = w.userId;
    o["title"] = w.title;
    addOptStr(o, "description", w.description);
    addOptStr(o, "category", w.category);
    o["points"] = w.points;
    addOptStr(o, "photo", w.photo);
    addOptStr(o, "desiredDate", w.desiredDate);
    o["status"] = w.status;
    addOptStr(o, "acceptedBy", w.acceptedBy);
    addOptStr(o, "memoryComment", w.memoryComment);
    addOptStr(o, "icon", w.icon);
    if (w.deleteOnCompletion) o["deleteOnCompletion"] = true;
    if (w.legacyV1) o["legacyV1"] = true;
    if (w.hasGaugeMovement) {
      JsonObject m = o["gaugeMovement"].to<JsonObject>();
      m["requestedPoints"] = w.movement.requestedPoints;
      m["exchangedPoints"] = w.movement.exchangedPoints;
      m["himDelta"] = w.movement.himDelta;
      m["herDelta"] = w.movement.herDelta;
      m["coupleMultiplier"] = w.movement.coupleMultiplier;
      m["coupleDelta"] = w.movement.coupleDelta;
    }
    if (w.hasCreatedAt) o["createdAt"] = toISO8601(w.createdAt);
    if (w.hasAcceptedAt) o["acceptedAt"] = toISO8601(w.acceptedAt);
    if (w.hasCompletedAt) o["completedAt"] = toISO8601(w.completedAt);
    if (w.hasCancelledAt) o["cancelledAt"] = toISO8601(w.cancelledAt);
    if (!w.readBy.empty()) {
      JsonArray rb = o["readBy"].to<JsonArray>();
      for (auto& r : w.readBy) rb.add(r);
    }
  }

  JsonObject gauges = root["gauges"].to<JsonObject>();
  gauges["couple"] = g_gauges.couple;
  gauges["him"] = g_gauges.him;
  gauges["her"] = g_gauges.her;

  JsonObject settings = root["gaugeSettings"].to<JsonObject>();
  JsonObject initial = settings["initial"].to<JsonObject>();
  initial["couple"] = g_gaugeSettings.initial.couple;
  initial["him"] = g_gaugeSettings.initial.him;
  initial["her"] = g_gaugeSettings.initial.her;
  settings["coupleMultiplier"] = g_gaugeSettings.coupleMultiplier;
  settings["coupleDailyDecay"] = g_gaugeSettings.coupleDailyDecay;

  if (g_clock.hasSynced) {
    JsonObject clock = root["clock"].to<JsonObject>();
    clock["hasSynced"] = true;
    clock["epoch"] = nowEpoch();
    clock["utcOffsetMinutes"] = g_clock.utcOffsetMinutes;
  }
  if (g_clock.hasLastDecayDate) root["lastDecayDate"] = g_clock.lastDecayDate;

  JsonArray logs = root["adminLog"].to<JsonArray>();
  for (auto& e : g_adminLog) {
    JsonObject o = logs.add<JsonObject>();
    o["id"] = e.id;
    o["adminId"] = e.adminId;
    o["action"] = e.action;
    o["gauge"] = e.gauge;
    o["before"] = e.before;
    o["after"] = e.after;
    addOptStr(o, "motif", e.motif);
    if (e.hasCreatedAt) o["createdAt"] = toISO8601(e.createdAt);
  }

  JsonArray notifs = root["notifications"].to<JsonArray>();
  for (auto& n : g_notifications) {
    JsonObject o = notifs.add<JsonObject>();
    o["id"] = n.id;
    o["userId"] = n.userId;
    o["type"] = n.type;
    addOptStr(o, "wishId", n.wishId);
    o["message"] = n.message;
    if (n.hasCreatedAt) o["createdAt"] = toISO8601(n.createdAt);
    if (n.hasReadAt) o["readAt"] = toISO8601(n.readAt);
  }

  JsonArray msgs = root["messages"].to<JsonArray>();
  for (auto& m : g_messages) {
    JsonObject o = msgs.add<JsonObject>();
    o["id"] = m.id;
    o["from"] = m.fromId;
    o["to"] = m.toId;
    o["text"] = m.text;
    if (m.hasCreatedAt) o["createdAt"] = toISO8601(m.createdAt);
    if (m.hasReadAt) o["readAt"] = toISO8601(m.readAt);
  }

  JsonArray cats = root["categories"].to<JsonArray>();
  for (auto& c : g_categories) {
    JsonObject o = cats.add<JsonObject>();
    o["name"] = c.name;
    o["icon"] = c.icon;
  }

  root["nextWishId"] = g_nextWishId;
  root["nextNotificationId"] = g_nextNotificationId;
  root["nextMessageId"] = g_nextMessageId;
  root["nextAdminLogId"] = g_nextAdminLogId;
  root["schemaVersion"] = 2;
}

bool saveStore() {
  StoreSnapshot previous = captureStore();
  auto rollback = [&]() {
    if (g_hasPersistedStore) restoreStore(g_persistedStore);
    else restoreStore(previous);
  };

  JsonDocument doc;
  saveStoreTo(doc);
  File f = LittleFS.open(DATA_TMP, "w");
  if (!f) { Serial.println("[DATA] ERREUR : ouverture /data.tmp impossible"); rollback(); return false; }
  size_t written = serializeJsonPretty(doc, f);
  f.close();
  if (written == 0) { LittleFS.remove(DATA_TMP); rollback(); return false; }

  File v = LittleFS.open(DATA_TMP, "r");
  if (!v) { LittleFS.remove(DATA_TMP); rollback(); return false; }
  JsonDocument check;
  DeserializationError err = deserializeJson(check, v);
  v.close();
  if (err || !check.is<JsonObject>() || !validateV2Store(check)) {
    Serial.printf("[DATA] ERREUR : /data.tmp invalide (%s), sauvegarde annulee\n",
                  err ? err.c_str() : "schema V2");
    LittleFS.remove(DATA_TMP);
    rollback();
    return false;
  }

  bool hadData = LittleFS.exists(DATA_FILE);
  if (hadData) {
    LittleFS.remove(DATA_BAK);
    if (!LittleFS.rename(DATA_FILE, DATA_BAK)) {
      Serial.println("[DATA] ERREUR : conservation de /data.bak impossible");
      LittleFS.remove(DATA_TMP);
      rollback();
      return false;
    }
  }
  if (!LittleFS.rename(DATA_TMP, DATA_FILE)) {
    Serial.println("[DATA] ERREUR : remplacement impossible, restauration de /data.bak");
    LittleFS.remove(DATA_TMP);
    if (!LittleFS.exists(DATA_FILE) && LittleFS.exists(DATA_BAK)) LittleFS.rename(DATA_BAK, DATA_FILE);
    rollback();
    return false;
  }
  rememberPersistedStore();
  Serial.println("[DATA] Donnees sauvegardees (atomique)");
  return true;
}

String exportStoreJSON() {
  JsonDocument doc;
  saveStoreTo(doc);
  String out;
  serializeJson(doc, out);
  return out;
}

bool importStoreJSON(const String& json, int* errorCode) {
  if (errorCode) *errorCode = 0;
  auto fail = [&](int code) {
    if (errorCode) *errorCode = code;
    return false;
  };
  Serial.printf("[DATA] Import demande : %u caracteres\n", json.length());
  JsonDocument source;
  DeserializationError err = deserializeJson(source, json);
  if (err) {
    Serial.printf("[DATA] Import refuse : JSON invalide (%s)\n", err.c_str());
    return fail(2);
  }
  if (!source["users"].is<JsonArray>() || !source["wishes"].is<JsonArray>()) {
    Serial.println("[DATA] Import refuse : utilisateurs ou envies absents");
    return fail(3);
  }
  if (source["users"].as<JsonArray>().size() == 0) {
    Serial.println("[DATA] Import refuse : aucun utilisateur");
    return fail(3);
  }
  int schema = source["schemaVersion"] | 1;
  if (schema > 2) {
    Serial.println("[DATA] Import refuse : schema trop recent");
    return fail(4);
  }

  JsonDocument staged;
  if (schema < 2 || !source["gauges"].is<JsonObject>()) {
    if (!migrateV1Document(json, source, staged)) return fail(5);
  } else {
    staged.set(source);
  }
  if (!validateV2Store(staged)) {
    Serial.println("[DATA] Import refuse : validation du store V2 echouee");
    return fail(6);
  }

  StoreSnapshot previous = captureStore();
  applyStoreFromJson(staged);
  if (!saveStore()) {
    Serial.println("[DATA] Import refuse : ecriture atomique echouee");
    restoreStore(previous);
    return fail(7);
  }
  Serial.println("[DATA] Import termine");
  return true;
}

bool hasLegacyArchive() { return LittleFS.exists(LEGACY_FILE); }

String exportLegacyJSON() {
  if (!hasLegacyArchive()) return "";
  File f = LittleFS.open(LEGACY_FILE, "r");
  if (!f) return "";
  String out = f.readString();
  f.close();
  return out;
}

bool hasV1Backup() { return LittleFS.exists(V1_BACKUP_FILE); }

String exportV1BackupJSON() {
  if (!hasV1Backup()) return "";
  File f = LittleFS.open(V1_BACKUP_FILE, "r");
  if (!f) return "";
  String out = f.readString();
  f.close();
  return out;
}

// ---------------------------------------------------------------------------
// Recherches
// ---------------------------------------------------------------------------
User* findUser(const String& id) {
  for (auto& u : g_users) if (u.id == id) return &u;
  return nullptr;
}

User* findPartnerOf(const String& userId) {
  for (auto& u : g_users) if (u.id != userId) return &u;
  return nullptr;
}

Wish* findWish(const String& id) {
  for (auto& w : g_wishes) if (w.id == id) return &w;
  return nullptr;
}

// ---------------------------------------------------------------------------
// Logique métier
// ---------------------------------------------------------------------------
int countCompletedWishes() {
  int n = 0;
  for (auto& w : g_wishes) if (w.status == "completed") n++;
  return n;
}

Wish* createWish(const String& userId, const String& title, const String& description,
                 const String& category, int points, const String& desiredDate) {
  Wish w;
  w.id = String(g_nextWishId++);
  w.userId = userId;
  w.title = title;
  w.description = description;
  w.category = category;
  w.points = clampPoints(points);
  w.desiredDate = desiredDate;
  w.status = "open";
  w.hasCreatedAt = true;
  w.createdAt = nowEpoch();
  g_wishes.push_back(w);
  return &g_wishes.back();
}

static String signedNumber(int value) {
  return (value >= 0 ? String("+") : String("")) + String(value);
}

int coupleGainForPoints(int exchangedPoints) {
  if (exchangedPoints <= 0 || g_gauges.couple >= 100 ||
      g_gaugeSettings.coupleMultiplier <= 0) return 0;
  return min(100 - g_gauges.couple,
             exchangedPoints * g_gaugeSettings.coupleMultiplier);
}

bool confirmWish(const String& wishId, const String& authorId,
                 GaugeMovement& movement, String& error) {
  Wish* w = findWish(wishId);
  if (!w || w->status != "accepted" || w->userId != authorId) {
    error = "Seul le bénéficiaire de l'envie peut confirmer sa réalisation.";
    return false;
  }
  if (w->acceptedBy.isEmpty() || w->acceptedBy == authorId) {
    error = "Le réalisateur de cette envie est introuvable.";
    return false;
  }
  User* maker = findUser(w->acceptedBy);
  User* author = findUser(authorId);
  if (!maker || !author) {
    error = "Les deux partenaires doivent exister pour confirmer l'envie.";
    return false;
  }

  bool makerIsSylvain = (maker->id == "Sylvain");
  bool authorIsSylvain = (author->id == "Sylvain");
  if (makerIsSylvain == authorIsSylvain) {
    error = "L'échange doit concerner les deux partenaires.";
    return false;
  }

  int& makerGauge = makerIsSylvain ? g_gauges.him : g_gauges.her;
  int& authorGauge = authorIsSylvain ? g_gauges.him : g_gauges.her;
  int exchanged = min(w->points, min(authorGauge, 100 - makerGauge));
  if (exchanged < 0) exchanged = 0;
  int coupleGain = coupleGainForPoints(exchanged);

  movement.requestedPoints = w->points;
  movement.exchangedPoints = exchanged;
  movement.himDelta = makerIsSylvain ? exchanged : -exchanged;
  movement.herDelta = makerIsSylvain ? -exchanged : exchanged;
  movement.coupleMultiplier = g_gaugeSettings.coupleMultiplier;
  movement.coupleDelta = coupleGain;

  StoreSnapshot previous = captureStore();
  bool deleteAfterCompletion = w->deleteOnCompletion;
  String confirmedWishId = w->id;
  String confirmedTitle = w->title;
  String confirmedMakerId = maker->id;
  String confirmingAuthorName = author->displayName;

  w->status = "completed";
  w->hasCompletedAt = true;
  w->completedAt = nowEpoch();
  w->hasGaugeMovement = true;
  w->movement = movement;
  makerGauge += exchanged;
  authorGauge -= exchanged;
  g_gauges.couple += coupleGain;

  String recap = "Lui " + signedNumber(movement.himDelta) +
                 " · Elle " + signedNumber(movement.herDelta) +
                 " · Couple " + signedNumber(movement.coupleDelta);
  String notificationWishId = confirmedWishId;
  if (deleteAfterCompletion) {
    for (size_t i = 0; i < g_wishes.size(); i++) {
      if (g_wishes[i].id == confirmedWishId) {
        g_wishes.erase(g_wishes.begin() + i);
        break;
      }
    }
    for (size_t i = g_notifications.size(); i > 0; i--) {
      if (g_notifications[i - 1].wishId == confirmedWishId) {
        g_notifications.erase(g_notifications.begin() + (i - 1));
      }
    }
    notificationWishId = "";
  }
  String confirmationMessage = confirmingAuthorName + " a confirmé « " + confirmedTitle +
                              " » — " + recap;
  if (deleteAfterCompletion) confirmationMessage += ". L'envie a été supprimée automatiquement.";
  addNotification(confirmedMakerId, "realization_confirmed", notificationWishId,
                  confirmationMessage);
  if (!saveStore()) {
    restoreStore(previous);
    error = "La confirmation n'a pas pu être enregistrée. Aucun point n'a été modifié et l'envie a été conservée.";
    return false;
  }
  return true;
}

static int* gaugeValue(const String& gauge) {
  if (gauge == "couple") return &g_gauges.couple;
  if (gauge == "him") return &g_gauges.him;
  if (gauge == "her") return &g_gauges.her;
  return nullptr;
}

static AdminLogEntry* addAdminLog(const String& adminId, const String& action,
                                  const String& gauge, int before, int after,
                                  const String& motif) {
  AdminLogEntry e;
  e.id = String(g_nextAdminLogId++);
  e.adminId = adminId;
  e.action = action;
  e.gauge = gauge;
  e.before = before;
  e.after = after;
  e.motif = motif;
  e.hasCreatedAt = true;
  e.createdAt = nowEpoch();
  g_adminLog.push_back(e);
  return &g_adminLog.back();
}

bool adjustGaugeAsAdmin(const String& adminId, const String& gauge, int value,
                        const String& motif, String& error) {
  User* admin = findUser(adminId);
  if (!admin || admin->role != "admin") {
    error = "Seul l'administrateur peut ajuster une jauge.";
    return false;
  }
  int* target = gaugeValue(gauge);
  if (!target || value < 0 || value > 100 || motif.isEmpty()) {
    error = "Jauge, valeur entre 0 et 100 et motif sont obligatoires.";
    return false;
  }
  if (*target == value) {
    error = "La jauge a déjà cette valeur.";
    return false;
  }
  int previous = *target;
  size_t previousLogs = g_adminLog.size();
  int previousNextLog = g_nextAdminLogId;
  *target = value;
  addAdminLog(adminId, "gauge_adjustment", gauge, previous, value, motif);
  if (!saveStore()) {
    *target = previous;
    g_adminLog.resize(previousLogs);
    g_nextAdminLogId = previousNextLog;
    error = "L'ajustement n'a pas pu être enregistré.";
    return false;
  }
  return true;
}

bool updateGaugeSettingsAsAdmin(const String& adminId, int coupleInitial, int himInitial,
                                int herInitial, int coupleMultiplier, int coupleDailyDecay,
                                const String& motif, String& error) {
  User* admin = findUser(adminId);
  if (!admin || admin->role != "admin") {
    error = "Seul l'administrateur peut modifier la configuration.";
    return false;
  }
  if (coupleInitial < 0 || coupleInitial > 100 || himInitial < 0 || himInitial > 100 ||
      herInitial < 0 || herInitial > 100 ||
      coupleMultiplier < 0 || coupleMultiplier > MAX_COUPLE_MULTIPLIER ||
      coupleDailyDecay < 0 || coupleDailyDecay > 100 || motif.isEmpty()) {
    error = "Les valeurs doivent être comprises entre 0 et 100, avec un motif obligatoire.";
    return false;
  }
  GaugeSettings previous = g_gaugeSettings;
  size_t previousLogs = g_adminLog.size();
  int previousNextLog = g_nextAdminLogId;
  g_gaugeSettings.initial.couple = coupleInitial;
  g_gaugeSettings.initial.him = himInitial;
  g_gaugeSettings.initial.her = herInitial;
  g_gaugeSettings.coupleMultiplier = coupleMultiplier;
  g_gaugeSettings.coupleDailyDecay = coupleDailyDecay;
  String detail = "Valeurs initiales " + String(coupleInitial) + "/" + String(himInitial) +
                  "/" + String(herInitial) + ", coefficient Couple " + String(coupleMultiplier) +
                  ", décroissance Couple " + String(coupleDailyDecay) + " — " + motif;
  addAdminLog(adminId, "gauge_settings", "settings", previous.coupleMultiplier,
              coupleMultiplier, detail);
  if (!saveStore()) {
    g_gaugeSettings = previous;
    g_adminLog.resize(previousLogs);
    g_nextAdminLogId = previousNextLog;
    error = "La configuration n'a pas pu être enregistrée.";
    return false;
  }
  return true;
}

bool resetActivityAsAdmin(const String& adminId, const String& scope, String& error) {
  User* admin = findUser(adminId);
  if (!admin || admin->role != "admin") {
    error = "Seul l'administrateur peut réinitialiser les données.";
    return false;
  }
  if (scope != "notifications" && scope != "wishes" && scope != "all") {
    error = "Portée de réinitialisation inconnue.";
    return false;
  }

  StoreSnapshot previous = captureStore();
  std::vector<String> removedWishIds;
  if (scope == "notifications") {
    g_notifications.clear();
    g_nextNotificationId = 1;
  } else if (scope == "wishes") {
    for (size_t i = g_wishes.size(); i > 0; i--) {
      if (g_wishes[i - 1].status == "open") {
        removedWishIds.push_back(g_wishes[i - 1].id);
        g_wishes.erase(g_wishes.begin() + (i - 1));
      }
    }
    for (size_t i = g_notifications.size(); i > 0; i--) {
      bool removed = false;
      for (const String& id : removedWishIds) if (g_notifications[i - 1].wishId == id) removed = true;
      if (removed) g_notifications.erase(g_notifications.begin() + (i - 1));
    }
  } else {
    g_wishes.clear();
    g_notifications.clear();
    g_adminLog.clear();
    g_gauges = g_gaugeSettings.initial;
    g_nextWishId = 1;
    g_nextNotificationId = 1;
    g_nextAdminLogId = 1;
    if (g_clock.hasSynced) {
      g_clock.hasLastDecayDate = true;
      g_clock.lastDecayDate = currentLocalDate();
    }
  }
  addAdminLog(adminId, "activity_reset", "system", 0, 0,
              scope == "all" ? "Réinitialisation de toute l'activité et des jauges" :
              scope == "wishes" ? "Suppression des envies disponibles" :
              "Suppression des notifications");
  if (!saveStore()) {
    restoreStore(previous);
    error = "La réinitialisation n'a pas pu être enregistrée.";
    return false;
  }
  return true;
}

Notification* addNotification(const String& userId, const String& type,
                              const String& wishId, const String& message) {
  Notification n;
  n.id = String(g_nextNotificationId++);
  n.userId = userId;
  n.type = type;
  n.wishId = wishId;
  n.message = message;
  n.hasCreatedAt = true;
  n.createdAt = nowEpoch();
  g_notifications.push_back(n);
  return &g_notifications.back();
}

static const char* rubriqueForType(const String& type) {
  if (type == "new_wish") return RUBRIQUE_PARTNER;
  if (type == "wish_accepted" || type == "wish_abandoned" ||
      type == "realization_confirmed" || type == "wish_cancelled") return RUBRIQUE_EXCHANGES;
  return "";
}

int countNotifications(const String& userId) {
  int n = 0;
  for (auto& notif : g_notifications) {
    if (notif.userId == userId && !notif.hasReadAt) n++;
  }
  return n;
}

int countUnreadForRubrique(const String& userId, const char* rubrique) {
  int n = 0;
  for (auto& notif : g_notifications) {
    if (notif.userId != userId || notif.hasReadAt) continue;
    if (rubriqueForType(notif.type) == rubrique) n++;
  }
  return n;
}

void markRubriqueNotificationsRead(const String& userId, const char* rubrique) {
  StoreSnapshot previous = captureStore();
  bool changed = false;
  for (auto& notif : g_notifications) {
    if (notif.userId != userId || notif.hasReadAt) continue;
    if (rubriqueForType(notif.type) == rubrique) {
      notif.hasReadAt = true;
      notif.readAt = nowEpoch();
      changed = true;
    }
  }
  if (changed && !saveStore()) restoreStore(previous);
}

// ---------------------------------------------------------------------------
// Messagerie du couple : fil unique à deux voix, plafonné en mémoire
// ---------------------------------------------------------------------------
Message* addMessage(const String& fromId, const String& toId, const String& text) {
  Message m;
  m.id = String(g_nextMessageId++);
  m.fromId = fromId;
  m.toId = toId;
  m.text = text;
  m.hasCreatedAt = true;
  m.createdAt = nowEpoch();
  g_messages.push_back(m);
  if (g_messages.size() > 200) {
    g_messages.erase(g_messages.begin(), g_messages.begin() + (g_messages.size() - 200));
  }
  return &g_messages.back();
}

int countUnreadMessages(const String& userId) {
  int n = 0;
  for (auto& m : g_messages) {
    if (m.toId == userId && !m.hasReadAt) n++;
  }
  return n;
}

void markMessagesRead(const String& userId) {
  StoreSnapshot previous = captureStore();
  bool changed = false;
  for (auto& m : g_messages) {
    if (m.toId != userId || m.hasReadAt) continue;
    m.hasReadAt = true;
    m.readAt = nowEpoch();
    changed = true;
  }
  if (changed && !saveStore()) restoreStore(previous);
}

// ---------------------------------------------------------------------------
// Sessions
// ---------------------------------------------------------------------------
static Session g_sessions[LM_SESSION_MAX];
static int g_sessionCursor = 0;

static String randomToken() {
  static const char hex[] = "0123456789abcdef";
  char buf[33];
  for (int i = 0; i < 16; i++) {
    buf[i * 2]     = hex[(int)random(16)];
    buf[i * 2 + 1] = hex[(int)random(16)];
  }
  buf[32] = 0;
  return String(buf);
}

Session* sessionCreate(const String& userId) {
  Session* s = &g_sessions[g_sessionCursor];
  g_sessionCursor = (g_sessionCursor + 1) % LM_SESSION_MAX;
  s->active = true;
  s->token = randomToken();
  s->userId = userId;
  s->flashError = "";
  s->flashSuccess = "";
  return s;
}

Session* sessionFind(const String& token) {
  if (token.isEmpty()) return nullptr;
  for (auto& s : g_sessions) if (s.active && s.token == token) return &s;
  return nullptr;
}

void sessionDestroy(const String& token) {
  for (auto& s : g_sessions) if (s.active && s.token == token) { s.active = false; s.token = ""; }
}
