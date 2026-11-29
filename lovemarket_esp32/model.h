#pragma once
#include <Arduino.h>
#include <vector>

static constexpr int MAX_WISH_POINTS = 10;
static constexpr int DEFAULT_COUPLE_MULTIPLIER = 10;
static constexpr int MAX_COUPLE_MULTIPLIER = 100;

// ---------------------------------------------------------------------------
// Modèle de données V2 - Love Market « envies » et trois jauges
//
// Cycle de vie d'une envie :
//   open -> accepted -> completed   (échange de points à la confirmation,
//                                    uniquement par le bénéficiaire)
//   accepted -> open                (abandon par le réalisateur)
//   accepted -> cancelled           (annulation par l'auteur, aucun point)
// ---------------------------------------------------------------------------

struct User {
  String id;
  String passwordHash;   // format "sel$sha256hex"
  String role;
  String displayName;
  bool hasLastSeenAt = false; time_t lastSeenAt = 0;
};

struct GaugeState {
  int couple = 0;
  int him = 25;
  int her = 25;
};

struct GaugeSettings {
  GaugeState initial;
  int coupleMultiplier = DEFAULT_COUPLE_MULTIPLIER;
  int coupleDailyDecay = 1;
};

struct GaugeMovement {
  int requestedPoints = 0;
  int exchangedPoints = 0;
  int himDelta = 0;
  int herDelta = 0;
  int coupleMultiplier = DEFAULT_COUPLE_MULTIPLIER;
  int coupleDelta = 0;
};

struct Wish {
  String id;
  String userId;         // auteur = bénéficiaire de l'envie
  String title;
  String description;
  String category;
  int points = 1;        // 1..10 : intensité de l'échange
  String photo;          // réservé V1.1 (jamais rempli en V1)
  String desiredDate;    // texte libre (« dès que possible », « le 12 juin »...)
  String status;         // open | accepted | completed | cancelled
  String acceptedBy;     // réalisateur (vide si open)
  String memoryComment;  // commentaire facultatif sur le moment réalisé
  String icon;           // vignette choisie (id de la bibliothèque ui, vide = icône de catégorie)
  bool deleteOnCompletion = false; // supprimer après validation par le bénéficiaire
  bool legacyV1 = false; // envie terminée avant la migration V2
  bool hasGaugeMovement = false;
  GaugeMovement movement;
  bool hasCreatedAt = false;   time_t createdAt = 0;
  bool hasAcceptedAt = false;  time_t acceptedAt = 0;
  bool hasCompletedAt = false; time_t completedAt = 0;
  bool hasCancelledAt = false; time_t cancelledAt = 0;
  std::vector<String> readBy;
};

struct Notification {
  String id;
  String userId;
  String type;           // new_wish | wish_accepted | wish_abandoned |
                         // realization_confirmed | wish_cancelled
  String wishId;
  String message;
  bool hasCreatedAt = false; time_t createdAt = 0;
  bool hasReadAt = false;    time_t readAt = 0;
};

struct Message {
  String id;
  String fromId;
  String toId;
  String text;
  bool hasCreatedAt = false; time_t createdAt = 0;
  bool hasReadAt = false;    time_t readAt = 0;
};

struct Category {
  String name;
  String icon;
};

struct AdminLogEntry {
  String id;
  String adminId;
  String action;
  String gauge;
  int before = 0;
  int after = 0;
  String motif;
  bool hasCreatedAt = false; time_t createdAt = 0;
};

struct ClockState {
  bool hasSynced = false;
  time_t baseEpoch = 0;
  uint32_t baseMillis = 0;
  int utcOffsetMinutes = 0;
  bool hasLastDecayDate = false;
  String lastDecayDate;
};

// Instantané complet utilisé pour restaurer le store après un échec d'écriture.
struct StoreSnapshot {
  std::vector<User> users;
  std::vector<Wish> wishes;
  std::vector<Notification> notifications;
  std::vector<Message> messages;
  std::vector<Category> categories;
  std::vector<AdminLogEntry> adminLog;
  GaugeState gauges;
  GaugeSettings settings;
  ClockState clock;
  int nextWishId;
  int nextNotificationId;
  int nextMessageId;
  int nextAdminLogId;
};

// Rubriques de navigation (badges de notifications)
#define RUBRIQUE_PARTNER   "partner"
#define RUBRIQUE_EXCHANGES "exchanges"
#define RUBRIQUE_MESSAGES  "messages"

// --- Store global (format data.json V2) ---
extern std::vector<User> g_users;
extern std::vector<Wish> g_wishes;
extern std::vector<Notification> g_notifications;
extern std::vector<Message> g_messages;
extern std::vector<Category> g_categories;
extern std::vector<AdminLogEntry> g_adminLog;
extern GaugeState g_gauges;
extern GaugeSettings g_gaugeSettings;
extern ClockState g_clock;
extern int g_nextWishId;
extern int g_nextNotificationId;
extern int g_nextMessageId;
extern int g_nextAdminLogId;

// --- Chargement / sauvegarde (LittleFS /data.json, écriture atomique) ---
StoreSnapshot captureStore();
void restoreStore(const StoreSnapshot&);
void loadStore();
bool saveStore();
String exportStoreJSON();
bool importStoreJSON(const String&, int* errorCode);
bool hasLegacyArchive();
String exportLegacyJSON();
bool hasV1Backup();
String exportV1BackupJSON();

// --- Temps ---
time_t nowEpoch();
String formatDateTimeFR(time_t, bool withSeconds = false);
String toISO8601(time_t);
time_t parseISO8601(const String&);
bool syncClockFromClient(time_t epoch, int utcOffsetMinutes);
String currentLocalDate();
bool applyDailyDecayIfNeeded();

// --- Recherches ---
User* findUser(const String& id);
User* findPartnerOf(const String& userId);
Wish* findWish(const String& id);

// --- Mots de passe (SHA-256 + sel, mbedTLS) ---
String sha256Hex(const String& data);
String hashPassword(const String& salt, const String& password);
bool verifyPassword(User& u, const String& password);
void applyFixedPasswords();

// --- Logique métier ---
int countCompletedWishes();
Wish* createWish(const String& userId, const String& title, const String& description,
                 const String& category, int points, const String& desiredDate);
bool confirmWish(const String& wishId, const String& authorId,
                 GaugeMovement& movement, String& error);
bool adjustGaugeAsAdmin(const String& adminId, const String& gauge, int value,
                        const String& motif, String& error);
int coupleGainForPoints(int exchangedPoints);
bool updateGaugeSettingsAsAdmin(const String& adminId, int coupleInitial, int himInitial,
                                int herInitial, int coupleMultiplier, int coupleDailyDecay,
                                const String& motif, String& error);
bool resetActivityAsAdmin(const String& adminId, const String& scope, String& error);
Notification* addNotification(const String& userId, const String& type,
                              const String& wishId, const String& message);
int countNotifications(const String& userId);
int countUnreadForRubrique(const String& userId, const char* rubrique);
void markRubriqueNotificationsRead(const String& userId, const char* rubrique);

// --- Messagerie du couple ---
Message* addMessage(const String& fromId, const String& toId, const String& text);
int countUnreadMessages(const String& userId);
void markMessagesRead(const String& userId);

// --- Sessions (cookie lm_sid, stockage RAM, flash messages par session) ---
#define LM_SESSION_MAX 6
struct Session {
  bool active = false;
  String token;
  String userId;
  String flashError;
  String flashSuccess;
};
Session* sessionCreate(const String& userId);
Session* sessionFind(const String& token);
void sessionDestroy(const String& token);
