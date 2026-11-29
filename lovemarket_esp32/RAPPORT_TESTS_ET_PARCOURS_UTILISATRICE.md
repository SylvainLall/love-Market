# Love Market V1 — Tests fonctionnels & parcours utilisatrice

**Date** : 23/11/2026 · **Firmware** : 1 113 944 octets (6 % APP) · **Carte** : ESP32-S3 N16R8
**Réseau** : connexion à la box `SFR_AD68` uniquement (mode `WIFI_STA`) → app accessible sur le LAN à http://192.168.1.80 (IP fixe configurée dans le sketch)

---

## 1. Travaux réalisés

### 1.1 Connexion à la box (mode STA, pour les tests)
- Constantes `STA_SSID` / `STA_PASS` en tête de `lovemarket_esp32.ino`, connexion en `WIFI_STA` avec timeout 15 s ; aucun point d'accès n'est créé.
- L'IP LAN est **fixe** (`WiFi.config` 192.168.1.80, box en 192.168.1.1, masque /24, appliqué avant `WiFi.begin`) et imprimée au boot (`[WIFI] Box connectee, IP reseau local : http://192.168.1.80`) : l'app devient testable depuis n'importe quel appareil de la maison, sans rejoindre l'AP.
- **Disponibilité** : si la box est injoignable, l'application reste inaccessible jusqu'au retour du réseau ; il n'y a aucun repli en point d'accès autonome.

### 1.2 Bug critique découvert par les tests et corrigé
**Toutes les routes contenant `{}` renvoyaient 404** (9 routes : `edit` GET/POST, `delete`, `accept`, `report-done`, `confirm`, `abandon`, `cancel`, `moments/{}/comment`).

Conséquence : le bouton « Modifier » était mort, et **aucun cycle d'envie n'était possible** — un utilisateur pouvait créer des envies que personne ne pouvait accepter, réaliser ni confirmer. L'application ne pouvait pas produire un seul moment partagé.

Cause technique : dans le core ESP32 3.1.1, `WebServer::on(const char*…)` construit un objet `Uri` de base dont `canHandle` est une **égalité exacte de chaîne**. Le support des `{}` vit dans la classe `UriBraces`, à utiliser explicitement. Correctif : 9 routes enveloppées dans `UriBraces(...)` + `#include "uri/UriBraces.h"`.

À noter sans complaisance : ce bug existait depuis le portage V0. Il n'avait jamais été détecté car les tests V0 ne couvraient que `/`, `/login` et la 404 — les routes d'action n'avaient jamais été testées. C'est l'illustration qu'un « ça marche » fondé sur des tests de pages seules ne vaut rien pour une application d'actions.

### 1.3 Suite de tests automatisée
Script `esp32-tests\test_v1.ps1` : 24 vérifications (routes, authentification, autorisation, cycle de vie complet, journalisation, sessions). **24/24 PASS** sur le firmware final.

---

## 2. Résultats des tests

| Domaine | Test | Résultat |
|---|---|---|
| Accès | `/` sans session → 302 login | PASS |
| Auth | mauvais mot de passe → message « Identifiants incorrects » | PASS |
| Auth | login Sylvain / Alice → 302 + cookie `lm_sid` | PASS |
| Pages | dashboard, mes envies, ses envies, échanges, moments, form, admin → 200 | PASS (7/7) |
| Cycle | POST /wishes (création) → 302 | PASS |
| Cycle | envie retrouvée par son id dans « Mes envies » | PASS |
| Cycle | Alice la voit dans « Ses envies » | PASS |
| Cycle | accept → 302 /exchanges | PASS |
| Cycle | report-done → 302 /exchanges | PASS |
| Cycle | confirm (par la bénéficiaire) → 302 /moments | PASS |
| Cycle | +3 ♥ crédités et visibles, échange dans le journal | PASS |
| Cycle | moment dans « Nos moments » + commentaire enregistré | PASS |
| Sécurité | `/admin` pour Alice → **403** (lien ⚙️ absent pour elle) | PASS |
| Sécurité | page inexistante → 404 soignée | PASS |
| Session | logout → cookie invalidé, accès dashboard refusé | PASS |

État des données laissé par les tests : 1 envie ouverte (« Une soirée jeux », déjà présente avant tests), 1 moment réalisé (« Soiree cinema cosy », 3 ♥ pour Alice, commenté), soldes Alice 123 ♥ / Sylvain 120 ♥.

---

## 3. Parcours utilisatrice — « Claire, 42 ans »

Parcours reconstruit à l'identique sur les pages capturées (HTML réel, libellés réels).

**Étape 0 — Accès.** Claire reçoit le nom du réseau et la clé, ou (via la box) l'adresse du LAN. Sur l'AP : une manipulation WiFi de plus sur son téléphone, la première fois. Sur le LAN : un simple lien. → *Friction d'entrée réelle en mode AP ; nulle en mode box.*

**Étape 1 — Connexion.** Écran sobre sur fond ivoire, carte centrée : « Love Market — Tes envies. Mes envies. Nos plaisirs. » Deux gros boutons `👩 Alice` / `🧑 Sylvain`, un champ mot de passe, un bouton. Deux taps et un mot de passe : c'est le bon format pour un compte à deux, pas de saisie d'identifiant. → *Bien : zéro champ de texte superflu. Défaut : « Nos plaisirs » affiche d'emblée un registre que toutes les utilisatrices ne partagent pas.*

**Étape 2 — Accueil.** « Bonjour Claire 💕 », un CTA « ✨ Ajouter une envie », deux mini-cartes « Les envies de Sylvain » cliquables, ses engagements en cours, les derniers moments, et en pied de page une ligne de progression : « 🏠 Coloc · 1 moment partagé · encore 4 pour être Complice · tes crédits : 123 ♥ ». Badge de notification « 1 » sur « Nos moments ». → *L'écran répond à la seule question qui compte (« quoi de neuf ? ») en un coup d'œil. La ligne de progression donne un objectif de couple sans coût de compréhension.*

**Étape 3 — Publier une envie.** Formulaire : titre (placeholder « Ex : une soirée romantique organisée par toi »), description (« Décris ton envie comme tu la ressens »), catégorie en select (Romantisme, Moments à deux, Surprises et sorties, Détente et évasion, **Intimité et complicité**, Loisirs et passions), valeur en crédits sous forme de pastilles `♥ 0 · gratuite / ♥ 1 · petite envie / ♥ 2 · envie simple / ♥ 3 · envie importante / ♥ 4 · grande envie`, période souhaitée en texte libre. Sous le formulaire : « La valeur en crédits est la récompense que gagnera ton/ta partenaire en réalisant cette envie. Une envie gratuite est aussi précieuse qu'une autre. » → *C'est la meilleure décision produit de l'app : les crédits sont nommés en termes d'envie et non de prix, la date n'est pas une contrainte, et le hint pré-empte la lecture transactionnelle. Une envie est publiée en moins d'une minute.*

**Étape 4 — Découverte par le partenaire.** Claire rouvre l'app plus tard (elle ne reçoit rien d'autre : pas de push). Badge sur « 💝 Ses envies ». Carte : titre, catégorie, `♥ 3`, description, et un bouton rose « 💗 J'aimerais réaliser cette envie » avec confirmation : « Tu te portes volontaire pour réaliser cette envie ? C'est un engagement libre, sans obligation de date. » → *Le vocabulaire est juste : « volontaire », « engagement libre », pas de due date. Exactement le ton qui désamorce la pression dans un couple.*

**Étape 5 — Réalisation et confirmation.** Le réalisateur signale (« Réalisation signalée ! … va confirmer »), la bénéficiaire confirme depuis son accueil, les crédits sont crédités à la réalisation. Microcopy : « Merci d'avoir confirmé ! Ce moment rejoint Nos moments. » → *Séquence en 3 écrans, sans ambiguïté sur qui doit agir ; les garde-fous d'autorisation fonctionnent (403 sur l'admin, confirm réservé à la bénéficiaire).*

**Étape 6 — L'album.** « Nos moments » affiche la carte du moment : catégorie, date, « Réalisé par Alice », « Pour Sylvain », « 3 ♥ pour Alice », description, et un champ « Un mot sur ce moment… ». C'est le cœur émotionnel du produit. → *Malheureusement sans photos (prévues V1.1), l'album reste textuel : pour ce public c'est la différence entre un carnet et un souvenir.*

**Étape 7 — Retour au quotidien.** Rien ne la fait revenir : pas de notification push, pas de rappel, la LED WS2812 de la carte ne s'aperçoit que si on regarde physiquement l'ESP32. Le badge interne n'existe que les yeux sur l'app. → *C'est là que le parcours se casse : la 2ᵉ session dépend de l'ouverture spontanée.*

---

## 4. Analyse froide — pertinence pour une femme de 40 ans

### 4.1 Ce qui cible correctement (constaté, preuves à l'appui)
1. **Design adulte et cohérent** : palette ivoire/rose poudré/vieux rose/bordeaux, serif Georgia sur les titres, cartes arrondies, animation d'apparition discrète, watermark floral ❦ à 5 %. C'est une identité, pas un thème par défaut. Mobile-first réel : nav basse 5 rubriques, cibles ≥ 44 px, boutons pleine largeur sous 600 px.
2. **Microcopy au-dessus du niveau amateur** : « sans aucune obligation », « engagement libre, sans obligation de date », « Aucun crédit n'est attribué, et c'est tout à fait ok », « Chaque chose en son temps ». Ce vocabulaire consentant est exactement ce qu'il faut pour qu'une envie ne se transforme pas en dette.
3. **La mécanique crédits est correctement encadrée** : monnaie-cœur, labels émotionnels dans le formulaire, hint explicite, envies gratuites valorisées. Le risque « je fais X contre Y points » a été réellement traité, pas seulement évacué.
4. **Parcours efficacement court** : connexion en 2 taps, publication < 1 min, boucle envie→réalisation→moment en 3 écrans, badges de notifications par rubrique. Le coût cognitif global est faible.
5. **La progression de couple** (Coloc → Complice → …) offre une notion d'horizon partagé sans classement ni compétition : bon choix pour ce public.

### 4.2 Ce qui est discutable (sans complaisance)
1. **Pas de push = moteur de rétention absent.** Un badge ne sert que si l'app est déjà ouverte. À 42 ans, avec un téléphone saturé d'apps qui réclament de l'attention, une app qui n'en réclame jamais est une app qu'on oublie. La LED de la carte est invisible depuis une autre pièce. **C'est le risque n°1 d'abandon.**
2. **« Love Market » / « Nos plaisirs » tensionne avec le design.** Le visuel dit « carnet doux », le nom dit « marché », la tagline dit « plaisirs ». Une partie du public visuel visé lira la subtilité ; une autre percevra un échange de services déguisé ou une app à sous-texte permanent. La catégorie « Intimité et complicité » suffit à porter ce registre quand c'est choisi — l'imposer sur l'écran d'accueil est un choix discutable.
3. **La pertinence est binaire : le produit ne fonctionne que si les deux jouent.** Une utilisatrice motivée face à un partenaire passif ne peut rien faire seule (par conception, assumée). Probabilité d'usage régulier ≈ probabilité que le couple s'y prête tous les deux. Aucun design ne corrige ça ; seul l'onboarding du partenaire compte.
4. **Album sans photo.** Pour ce public, les photos portent l'essentiel de la valeur émotionnelle d'un album. L'absence (comblée en V1.1) limite « Nos moments » à un journal de bord.
5. **Frictions d'accès et de session** : en AP autonome, manipulation WiFi au premier usage ; sessions en RAM (6 max) → chaque redémarrage de la carte déconnecte les téléphones (constaté pendant les tests : redirection login après reflash). Pas de HTTPS (réseau local fermé : risque faible, mais à connaître).
6. **Détails qui décrédibilisent** : « Des que possible » sans accent dans les données, description « Test description » visible en production, dates au format brut `23/11/2026 13:25` là où « ce midi », « hier » serait plus vivant.
7. **Détails techniques** : sélecteur CSS `:has()` (pastille de crédit sélectionnée) dégradé silencieusement sur navigateurs anciens ; contrastes gris `#8a7c72` sur ivoire proches du seuil WCAG AA en petit texte ; emoji `🧑` pour Sylvain face à `👩` pour Alice (incohérence mineure).
8. **Culturel** : l'admin est figé à Sylvain. Pour une app pensée pour elle, ça assigne le rôle « technique » au partenaire homme. Détail, mais lisible.

### 4.3 Expérience probable (estimation, pas compliment)
- **Première session** : très bonne. Onboarding nul-friction, premières envies publiées, premier moment dans l'album. Effet « vraie app » crédible grâce au design.
- **Semaine 1-2** : correcte si les deux partenaires jouent ; les badges et l'album créent un rituel.
- **Semaine 3+ sans évolutions** : décroissance probable. Sans push ni photos, la source de nouveauté tarit (quelques envies publiées, l'album ne se renouvelle pas, l'app redevient une page ouverte par politesse). Estimation honnête de durée de vie en l'état : **2 à 3 semaines de curiosité**, puis usage résiduel.
- **Avec push + photos** : le produit passe de « gadget charmant » à « rituel de couple » — c'est là que réside le vrai potentiel, et c'est atteignable (l'ESP32 est maintenant sur le LAN : il peut notifier le téléphone).

### 4.4 Verdict
- **Technique** : sain après correction du bug `{}` — 24/24, autorisations correctes, persistance atomique, redémarrages propres. Le produit n'était pas utilisable hier ; il l'est aujourd'hui.
- **Produit** : le design et le ton sont objectivement adaptés au public visé — plus que la moyenne des projets de ce type. Le « cool » actuel est élégant et doux, pas spectaculaire ; il tient plus à la microcopy qu'aux pixels.
- **Le point de bascule n'est pas l'esthétique, c'est le retour d'information** : tant que l'app ne vient pas à l'utilisatrice (push) et ne garde pas la trace visuelle des moments (photos), elle restera une belle curiosité. Ces deux évolutions sont connues, planifiées et désormais techniquement débloquées par la connexion à la box.

### 4.5 Recommandations hiérarchisées
| Prio | Recommandation | Justification |
|---|---|---|
| P0 | **Notification push** vers le téléphone (ex. POST vers ntfy.sh / webhook local dès qu'une envie est publiée ou confirmée) — la connexion STA la rend possible | Compense l'absence totale de réactivité sortante ; débloque l'usage quotidien |
| P0 | **Photos dans « Nos moments »** (V1.1 prévu) | Cœur émotionnel de l'album pour ce public |
| P1 | Retagline d'accueil (remplacer « Nos plaisirs » par un registre neutre-affectif) et réflexion sur le nom | Réduit la lecture transactionnelle/sexualisée par défaut |
| P1 | Dates relatives (« hier », « ce midi ») + corriger les accents des données | Perçu « soigné » à chaque écran |
| P2 | Manifest PWA (installation sur l'écran d'accueil, icône, couleur de thème) | Perception « vraie app », accès en 1 tap |
| P2 | Fallback sans `:has()`, contrastes AA, emoji Sylvain | Robustesse sur vieux téléphones |
