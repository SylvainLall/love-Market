# Love Market (ESP32) — Audit UX

**Date** : 29/11/2026 · **Audit** : skill `ux-audit` (scanner déterministe + parcours qualitatif)
**Périmètre** : 39 écrans HTML capturés par la suite de tests (`esp32-tests/out_tests/*_20261128_234534.html`), sources (`ui.cpp`, `pages_main.cpp`, `pages_partner.cpp`, `pages_admin.cpp`, `lovemarket_esp32.ino`, `model.h`/`model.cpp`), CSS embarqué (18 162 octets), rapport de tests V1.
**Preuves** : HTML réellement servi par la carte (captures) — la carte était hors ligne au moment de l'audit, aucune mesure de latence en direct n'a donc pu être faite.
**Verdict en une ligne** : l'app n'est pas « mal dessinée », elle est **mal finie** — deux bugs de génération HTML cassent des états visuels entiers, rien n'est mis en cache (18 Ko re-téléchargés à chaque clic), et aucun bouton ne réagit pendant l'envoi : c'est la combinaison exacte qui donne la sensation de « pas fluide ».
**Verdict navigation** : une seule ligne de liste (vignette + titre + points + « Voir le détail ») sert les quatre états d'une envie sur cinq écrans, le même objet apparaît dans jusqu'à quatre onglets, et l'album (« Notre histoire ») n'a pas d'emplacement dans la navigation — l'utilisateur ne peut pas savoir où il en est sans ouvrir chaque détail.
**Plan du rapport** : §1-7 première impression et fluidité (F1-F20) · §8 navigation et architecture de l'information · §9 choix des composants · §10 correctifs associés (F21-F33) · §11 re-audit.

---

## 1. Contexte

| | |
|---|---|
| Produit | App de couple (2 utilisateurs) servie par un ESP32-S3 sur le LAN |
| Public & terminal | Usage au téléphone, à une main, sur écran tactile |
| Point d'entrée | `http://192.168.1.80` → écran de connexion (choix du profil + mot de passe) |
| 3 tâches cœur | 1) publier une envie, 2) se porter volontaire sur une envie de l'autre, 3) confirmer la réalisation |
| Contraintes | Serveur mono-thread lent, sessions en RAM (perdues au reboot), pas de push, pas de JS obligatoire, CSS en PROGMEM |

---

## 2. Parcours de première connexion — « quelqu'un qui débarque »

**Étape 1 — Connexion** (`login_page_…html`, `pages_main.cpp:8-47`)
Ce qu'on voit : « Love Market », « Tes envies. Mes envies. Nos plaisirs. », deux boutons Alice / Sylvain, un mot de passe.
Verdict : **friction**. Aucune phrase n'explique ce qu'est le produit ni ce qu'on va y faire — le seul indice est une tagline ambiguë. Si on valide sans avoir choisi de profil, un `alert()` du navigateur (« Choisis d'abord Alice ou Sylvain », `pages_main.cpp:35`) surgit : première rupture visuelle avant même d'être entré. Échoue à : *purpose*, *vocabulary*.

**Étape 2 — Accueil** (`dashboard_initial_…html`)
Ordre réel : erreurs/succès → bandeau « Depuis ta dernière visite » → hero « Bonjour Sylvain » + CTA → **panneau de 3 jauges** → vedette → envies du partenaire → engagements → inspiration du jour.
Verdict : **friction**. Le bandeau « Depuis ta dernière visite » (`pages_main.cpp:102`) est la meilleure idée de l'app pour pallier l'absence de push. Mais le premier bloc de contenu est un tableau de comptes (« Notre Couple 0 % · Lui 25 % · Elle 25 % ») dont rien n'explique la sémantique : un nouveau venu ne peut pas deviner ce que mesure « Lui ». Et les trois jauges sont rendues **sans leur code couleur** (bug F1) : trois barres identiques. Le contenu humain (les envies de l'autre) arrive après la comptabilité. Échoue à : *purpose*, *vocabulary*, *next action*.

**Étape 3 — Publier une envie** (`new_wish_form_…html`, 21 144 octets)
Verdict : **friction forte**. Titre/description/catégorie sont justes. Puis viennent 31 vignettes radio dont **aucune n'apparaît sélectionnée** (bug F2) — l'utilisateur ne sait pas si son choix a été pris en compte. Puis le curseur « Intensité de l'envie » avec un paragraphe de 3 lignes (`new_wish_form:62`) qui explique une mécanique à somme nulle au pire moment : *« le réalisateur gagne autant de points que le bénéficiaire en perd »*. L'écran le plus lourd de l'app (21 Ko, non compressé, non caché) est aussi celui qui demande le plus de lecture. Échoue à : *progress*, *vocabulary*.

**Étape 4 — Découvrir une envie de l'autre** (`compact_partner_…html`)
Verdict : **friction**. La carte de liste n'offre que « Voir le détail » (`.btn-sm`, 34 px de haut) : l'action engageante (« Je me porte volontaire ») est cachée derrière un écran supplémentaire. Trois tapes et trois rechargements complets (avec 18 Ko de CSS à chaque fois) pour un seul engagement. Échoue à : *next action*.

**Étape 5 — S'engager** (`detail_open_syl_…html`)
Verdict : **bloquant pour la confiance**. Le titre de la page est générique (« Détail de l'envie », ligne 21) et le titre de l'envie est répété deux fois de plus (lignes 22 et 25). Le lien de retour est codé en dur « ← Retour à ses envies » (ligne 20) même quand on vient du dashboard ou de « Mes envies » : le retour ment. La confirmation passe par un `confirm()` du navigateur (ligne 34) — le message le plus délicat du produit (« engagement libre, sans obligation de date ») s'affiche dans une boîte grise avec l'URL de la carte. Puis le POST part sans aucun feedback : le bouton ne change pas d'état. Échoue à : *orientation*, *reward*, *progress*.

**Étape 6 — Messages** (`messages_alice_…html`)
Verdict : **friction**. Aucune actualisation : pour voir la réponse il faut recharger la page soi-même. Les bulles n'indiquent pas qui parle, l'heure est un timestamp brut en 11 px (« 28/11/2026 23:45 »), le textarea n'a pas de label (uniquement un placeholder), `maxlength="500"` sans compteur, et il n'y a pas d'état vide. Le badge non-lu de la nav affiche « 1 » sans texte accessible. Échoue à : *reward*, *orientation*.

**Étape 7 — Revenir**
Verdict : **bloquant pour la rétention**. Le seul rappel d'existence est le badge de nav (visible uniquement si l'app est déjà ouverte) et une animation `nav-pulse` infinie. Aucune notification sortante, aucun manifest PWA (pas d'icône sur l'écran d'accueil), aucune page hors ligne : si le WiFi de la carte tombe, c'est la page d'erreur du navigateur.

---

## 3. Constats

### P0 — cassent une tâche ou touchent tous les écrans

**F1. Les jauges perdent leur code couleur (attribut `class` malformé)** — critique · tous les écrans à jauges · 1 ligne
- Preuve : `ui.cpp:41` → `String s = "<div class=\"gauge-row \"" + colorClass + "\">\n";` rend `class="gauge-row "gauge-couple">` (`dashboard_initial:26,31,36`, `admin_gauges:28,33,38`, 8 écrans). **Observé.**
- Cause racine : le guillemet fermant est concaténé *avant* la variable.
- Impact : le navigateur lit `class="gauge-row "` puis un attribut parasite `gauge-couple`. Les règles `.gauge-couple .progress-fill`, `.gauge-him`, `.gauge-her` (`ui.cpp:619-621`) ne s'appliquent **jamais** : les trois jauges sont visuellement identiques, et la distinction Couple/Lui/Elle — seul repère non textuel du panneau — n'existe pas.
- Fix :
  ```cpp
  String s = "<div class=\"gauge-row " + colorClass + "\">\n";
  ```

**F2. Aucune vignette n'est jamais sélectionnée (attribut `checked` mangé)** — critique · chaque formulaire d'envie · 4 lignes
- Preuve : `pages_main.cpp:260-267` → le fragment conditionnel est inséré avant le guillemet fermant : rend `value="" checked" />` et `value="heart2"" />` sur les 31 radios (`new_wish_form:29-60`, `offline_new`, `syl_wishes_new`, `vocab_new`). **Observé.**
- Impact : le navigateur crée un attribut nommé `checked"` — qui n'est pas `checked`. Conséquence en cascade : (a) la vignette par défaut « de la catégorie » n'est pas cochée à la création ; (b) en **édition**, la vignette actuelle de l'envie n'est pas restaurée, donc l'utilisateur voit un choix différent de celui qu'il a fait ; (c) le CSS `.icon-pick label:has(input:checked)` (`ui.cpp:704,708`) ne s'applique jamais → **aucun retour visuel de sélection**, le tap semble sans effet.
- Fix :
  ```cpp
  b += "<label class=\"ipick\"><input type=\"radio\" name=\"icon\" value=\"\"" +
       (curIcon.isEmpty() ? " checked" : "") +
       " /><span class=\"ipick-box\">" + categoryIcon(category) + …
  // idem ligne 265-267 pour le cas général
  ```

**F3. Aucune mise en cache : 18 162 octets de CSS re-téléchargés à chaque navigation** — critique · chaque changement d'écran · 1 ligne
- Preuve : `lovemarket_esp32.ino:147-149` sert `/style.css` et `/favicon.svg` via `send_P` sans aucun en-tête ; `Cache-Control`/`ETag` sont absents de tout le projet (scanner `S-NO-CACHE`). **Observé.**
- Impact : c'est la cause n°1 de la sensation de lenteur. Sur un serveur mono-thread à ~160 MHz, chaque clic repaie le transfert complet de la feuille de style + le favicon, en plus du HTML (3,5 à 21 Ko). Le temps de réponse du serveur n'y changera rien tant que ces octets repartent à chaque fois.
- Fix :
  ```cpp
  server.on("/style.css", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "public, max-age=86400");
    server.send_P(200, "text/css", LM_STYLE_CSS);
  });
  ```
  Gain complémentaire : gzip du CSS en PROGMEM (`Content-Encoding: gzip`), ~70 % d'octets en moins.

**F4. Aucun feedback pendant l'envoi, aucune protection anti double-tap** — critique · 43 formulaires POST · ~10 lignes
- Preuve : scanner `H-NO-SUBMIT-GUARD`, 43 occurrences (admin 11x, détail d'envie, messages, login…) ; aucun `disabled`, aucun état « en cours », pas de `aria-live` sur les messages flash (`S-NO-LIVE-REGION`). La suite de tests contient déjà `double_confirm`, `auto_double_confirm`. **Observé.**
- Impact : entre le tap et la réponse de l'ESP32, l'écran ne bouge pas. L'utilisateur retape → envies en double, double confirmation, jauges faussées. C'est le deuxième facteur direct du « pas fluide ».
- Fix (une seule fois, dans le layout `renderPage` et `renderBarePage`) :
  ```html
  <script>document.addEventListener('submit',function(e){var b=e.target.querySelector('[type=submit]');
  if(b){b.disabled=true;b.dataset.t=b.textContent;b.textContent='…';}},true);</script>
  ```
  Et envelopper les flashs dans `<div role="status" aria-live="polite">`.

### P1 — dégradent l'expérience cœur ou la première impression

**F5. Dialogues natifs `alert()` / `confirm()`** — haut · 12 endroits · moyen
- Preuve : `pages_main.cpp:35` (login), `pages_partner.cpp:155,159,176,181` (suppression, volontariat, abandon, annulation), `pages_admin.cpp:120`, rendus dans `admin_gauges:106-126` et les pages de détail. **Observé.**
- Impact : rupture totale avec l'identité « carnet doux ». Le message produit le plus sensible du produit (l'engagement libre) arrive dans une modale système avec l'URL de la carte, un bouton « Annuler » et aucun style. Sur mobile, la modale native masque le contexte.
- Fix : remplacer par un écran/bandeau de confirmation maison (une carte, deux boutons stylés), ou par un état « confirmer ? » inline sur le bouton. Le `alert()` du login devient un message d'erreur dans le formulaire existant (`.error`, déjà en place ligne 14).

**F6. Contraste du texte explicatif sous le seuil AA** — haut · 17 usages · 1 ligne
- Preuve (mesurée) : `--gris #99888f` sur `--fond #fdf9f7` = **3,20:1** ; sur `--card #fffefc` = **3,32:1** (AA exige 4,5:1). `--or #b08d57` sur `--fond` = **2,95:1** (échoue même au seuil grand texte de 3:1). Utilisé par `.subtitle` (`ui.cpp:444`, 14,7 px) et `.hint` (`ui.cpp:553`, 13,6 px). **Observé.**
- Impact : ce sont précisément les textes qui expliquent (sous-titres, hints, légendes de jauges en 11 px) qui sont les moins lisibles — sur un téléphone en plein jour, le nouveau venu ne lit pas la phrase qui devait l'aider.
- Fix : `--gris: #7a6a70;` (≈ 5,0:1) et ne jamais poser `--or` directement sur le fond pour du texte.

**F7. Cibles tactiles et tailles de texte sous le plancher** — haut · chaque écran · faible
- Preuve : `.btn-sm { min-height: 34px; font-size: .72rem }` (`ui.cpp:666`) — c'est le bouton « Voir le détail » et « Utiliser cette idée », les deux actions les plus cliquées de l'app. `.bottomnav a` en 11 px (`ui.cpp:377`), `.msg-time` 11 px (`ui.cpp:422`), `.chip` 12 px. **Observé.**
- Impact : 34 px < 44 px = taps manqués, et le taux de tap manqué sur une liste de cartes est ce qui fait dire « ça ne répond pas ».
- Fix : `.btn-sm { min-height: 44px; padding: 10px 18px; font-size: .85rem; }`, libellés de nav à 12 px minimum.

**F8. L'action primaire est cachée derrière un écran de détail** — haut · tâche cœur n°2 · moyen
- Preuve : `compact_partner:26-30` — la carte de liste ne propose que « Voir le détail » ; la vedette du dashboard idem (`pages_main.cpp:129`). L'engagement n'existe que sur `detail_open_syl:34`. **Observé.**
- Impact : 3 écrans + 3 rechargements (avec F3 non corrigé) pour une seule action. Chaque écran intermédiaire est une occasion d'abandonner.
- Fix : sur la carte de liste du partenaire, mettre directement « Je me porte volontaire » en action primaire, le détail devenant un tap sur le titre.

**F9. Page détail : titre générique, contenu répété, onglet actif faux** — moyen · tâche cœur n°2 · faible
- Preuve : `detail_open_syl:21-25` → `<h1>Détail de l'envie</h1>`, puis le titre de l'envie en subtitle, puis le même titre dans la carte (scanner `H-DUPLICATE-COPY`, 8 écrans). Le lien de retour est dérivé du **statut** de l'envie (`pages_partner.cpp:104-117`) — mieux qu'un lien codé en dur, mais il ignore la provenance réelle. Surtout, `pages_partner.cpp:197` passe ce `backPath` comme `currentPath` au layout : la surbrillance de l'onglet suit la destination du retour, pas l'écran affiché. Comme `/history` n'est pas dans la nav (F23), les détails d'envies réalisées n'ont **aucun onglet actif** (`detail_completed`, `legacy_detail` : 0 occurrence de `nav-active`, contre 1 pour `detail_open_alice` et `detail_accepted_syl`). **Observé.**
- Impact : sur l'écran le plus consulté après une réalisation, l'utilisateur perd son repère de navigation — rien ne lui dit où il est.
- Fix : `<h1>` = titre de l'envie, supprimer le doublon subtitle, passer le vrai chemin courant à `renderPage` (`/wishes/{id}` avec une règle de surlignage par statut) et mémoriser la provenance (`?from=`) pour le lien de retour.

**F10. Mécanique de points à somme nulle, en contradiction avec le ton** — haut · produit · décision
- Preuve : `new_wish_form:62` → « De 1 à 10 points. À la validation, le réalisateur gagne autant de points que le bénéficiaire en perd, dans la limite des jauges. Chaque point échangé ajoute 10 % à Notre Couple ». Badges « 8 points » partout (`compact_partner:29`). Jauges « Lui »/« Elle » (`ui.cpp:70-71`). **Observé.**
- Impact : le mot « points » + « en perd » transforme un cadeau en dette et installe une comptabilité de couple — exactement ce que le reste du microcopy (« sans aucune obligation », « Chaque chose en son temps ») essaie de désamorcer. Le hint de 3 lignes au milieu du formulaire impose cet effort de lecture au moment de créer.
- Fix (à trancher) : garder la mécanique mais changer le cadrage — reprendre le vocabulaire affectif de la V1 (♥), formuler en gain partagé (« vous gagnez tous les deux »), déplacer l'explication complète dans l'admin/aide et ne laisser sur le formulaire qu'une phrase ≤ 12 mots. Remplacer « Lui »/« Elle » par les prénoms.

**F11. Microcopy et données qui décrédibilisent** — moyen · tous les écrans · faible
- Preuve : « Les envies **de Alice** » (`dashboard_initial:43`, `compact_partner:20`) ; timestamps bruts `28/11/2026 23:43` sur 8+ écrans (scanner `H-RAW-DATE`) ; données sans accents (« Description complete … un moment a deux », `detail_open_syl:29` ; « Des que possible ») ; libellé de badge sans texte accessible (`messages_alice:45,50`). **Observé.**
- Fix : `« Les envies d'` + prénom ; dates relatives (`aujourd'hui`, `hier`, `il y a 3 j`) avec l'absolute en `title` ; ré-accents dans `data.json` ; `<span class="nav-badge" aria-label="1 non lu">1</span>`.

**F12. Messagerie sans vie** — moyen · tâche de rétention · moyen
- Preuve : `messages_alice:22-29` — pas d'auteur sur les bulles, timestamp brut 11 px, textarea sans label ni compteur (`H-UNLABELLED-FIELD`), pas d'état vide, aucune actualisation ; le formulaire `msg-form` ne propose aucun moyen de voir arriver la réponse. **Observé.**
- Fix : nom + heure relative par bulle, `<label class="sr-only">` sur le textarea, compteur `x/500`, état vide chaleureux, et rafraîchissement léger (`<meta http-equiv="refresh" content="30">` sur cette page uniquement, ou un `fetch` du fil toutes les 20 s).

**F13. Login : pas d'explication, `alert()`, déconnexion en GET** — moyen · première impression · faible
- Preuve : `pages_main.cpp:11-25` (aucune phrase d'explication du produit, choix du profil obligatoire avant le mot de passe) ; `pages_main.cpp:35` (`alert`) ; `lovemarket_esp32.ino:202` (`/logout` en `HTTP_GET`, scanner `S-GET-MUTATION`) placé dans la topbar à côté du lien admin (`ui.cpp:274-279`). **Observé.**
- Impact : un `GET /logout` peut être déclenché par un préchargement du navigateur ou un tap voisin — et comme les sessions sont en RAM, toute déconnexion fait perdre le contexte.
- Fix : une phrase sous la tagline (« Vos envies, vos moments, rien qu'à vous deux. ») ; validation inline ; `/logout` en POST avec un petit formulaire, et éloigné visuellement du lien admin.

**F14. Sémantique accessible de la navigation** — moyen · 31 écrans · faible
- Preuve : `<nav>` sans `aria-label` (`H-NAV-NO-LABEL`, 31 écrans) ; élément actif marqué par la seule classe `.nav-active` (`ui.cpp:289`, `H-NO-ARIA-CURRENT`, 21 écrans). **Observé.**
- Fix : `<nav aria-label="Navigation principale">` et `aria-current="page"` quand `navClass()` renvoie `nav-active`.

### P2 — robustesse, accessibilité fine, perception « vraie app »

- **F15. Pas de PWA** (`S-NO-PWA`, `H-MANIFEST`, `H-THEMECOLOR`) : ni manifest, ni `theme-color`, ni service worker. Conséquence produit : pas d'icône sur l'écran d'accueil (l'accès repasse par l'URL ou les favoris), et pas de page « la carte ne répond pas » quand le WiFi tombe. Un manifest de 10 lignes + un shell hors ligne en cache change la perception plus qu'un redesign.
- **F16. Mouvement permanent sans opt-out** : `nav-pulse` en `infinite` 1,8 s (`ui.cpp:398-402`), aucune `@media (prefers-reduced-motion)` (`C-NO-REDUCED-MOTION`). Un badge qui pulse en continu sur tous les écrans fatigue et coûte de la batterie.
- **F17. `:has()` sans repli** (`ui.cpp:704,708`) : même après F2, la sélection de vignette restera invisible sur les WebViews anciens. Doubler avec une classe rendue côté serveur (`.is-selected`).
- **F18. Admin : champs sans label** (`admin_gauges:63-66`, 4 inputs number dans un tableau, le libellé est dans le `<td>` voisin donc non associé) ; libellés « Lui initial » / « Elle initial » sans unité ni plage expliquée ; 6 `confirm()` pour supprimer une catégorie.
- **F19. Poids de l'écran de création** : 21 144 octets, dont l'essentiel est 31 SVG inline (`new_wish_form:29-60`). Une fois F3 réglé le HTML reste le plus lourd de l'app : regrouper les vignettes en sprite `<symbol>` ou n'en afficher que 12 avec un « plus » réduit l'écran de ~60 %.
- **F20. Sessions en RAM** : chaque reboot/reflash déconnecte les deux téléphones sans explication. Persistant le store de sessions (ou en affichant « la carte a redémarré, reconnecte-toi »), la perte devient compréhensible au lieu d'être vécue comme un bug.

---

## 4. Scan automatisé

```
UX SCAN | 39 html, 0 css, 4 source files | 349 findings
== CRITICAL (150) == H-ATTR-MALFORMED (31x par écran de formulaire), H-ATTR-QUOTE-IN-NAME (3x par écran à jauges), S-ATTR-QUOTE-ORDER (pages_main.cpp:261,266)
== HIGH (19)    == C-TAP-TARGET (.btn-sm 34px), H-UNLABELLED-FIELD (4 fichiers), S-NO-CACHE
== MEDIUM (152) == H-NATIVE-DIALOG (12), H-NO-SUBMIT-GUARD (43), H-NAV-NO-LABEL (31), H-NO-ARIA-CURRENT (21), H-BADGE-NO-TEXT, C-HAS-NO-FALLBACK, C-NO-REDUCED-MOTION, C-SMALL-TEXT (14), S-NATIVE-ALERT, S-NATIVE-CONFIRM, S-NO-LIVE-REGION, S-GET-MUTATION
== LOW (28)     == C-INFINITE-ANIM, H-DUPLICATE-COPY (8), H-RAW-DATE (11)
```

Vérification : F1, F2, F4, F5, F6, F7, F9, F11, F13, F14 ont été **confirmés en ouvrant le fichier source et la capture** correspondante. Les contrastes (F6) ont été recalculés indépendamment à partir des variables CSS. Les latences réelles n'ont **pas** pu être mesurées (carte hors ligne) : F3 et F4 s'appuient sur l'absence d'en-têtes et de garde dans le code, pas sur un chronométrage.

---

## 5. Mesures

| Indicateur | Valeur | Cible | État |
|---|---|---|---|
| Pire contraste texte | 3,20:1 (`--gris` sur `--fond`) | ≥ 4,5:1 | ✗ |
| Contraste accent | 2,95:1 (`--or` sur `--fond`) | ≥ 3:1 | ✗ |
| Plus petite cible tactile | 34 px (`.btn-sm`) | ≥ 44 px | ✗ |
| Plus petit texte de corps | 11 px (nav, `.msg-time`) | ≥ 12 px | ✗ |
| Poids HTML / écran | 3,5 Ko (messages) → 21 Ko (création) | < 30 Ko | ✓ |
| Poids CSS, mis en cache | 18 162 octets, **non caché** | caché | ✗ |
| Requêtes par écran | 2 (HTML + CSS), 0 ressource externe | ≤ 3 | ✓ |
| Tapes pour la tâche cœur n°2 | 3 (liste → détail → confirm) + rechargement | ≤ 2 | ✗ |
| `env(safe-area-inset-bottom)` | présent (`ui.cpp:376,425,437`) | présent | ✓ |
| Double-submit protégé | 0 / 43 formulaires | tous | ✗ |

---

## 6. Ce qui fonctionne déjà (à ne pas casser)

- **Le bandeau « Depuis ta dernière visite »** (`pages_main.cpp:84-104`) : il compte les nouvelles envies, les volontariats, les confirmations et les moments depuis la dernière session. C'est la bonne réponse à l'absence de push, et c'est rare. À rendre plus visible, pas à remplacer.
- **La banque d'idées** (48 idées, `dashboard_initial:51-69`, `/wishes/new?idea=N`) : elle supprime l'angoisse de la page blanche et pré-remplit le formulaire. Meilleure décision de rétention de l'app.
- **Les états vides sont écrits** (« Aucune envie publiée pour le moment — c'est le bon moment pour en parler ce soir », « Chaque chose en son temps ») : ils enseignent au lieu de constater.
- **Icônes SVG en trait fin** partout (nav, catégories, vignettes) avec `aria-hidden="true"`, pas d'emoji dans la navigation : cohérent et net.
- **Jauges correctement balisées** : `role="progressbar"` + `aria-valuemin/max/now` + `aria-label` (`ui.cpp:43`) — une fois F1 corrigé, l'accessibilité de ce composant est bonne.
- **Mobile-first réel** : nav basse à 5 rubriques, topbar collante, `safe-area-inset` géré, boutons pleine largeur sous 600 px.
- **Microcopy du consentement** (« sans aucune obligation », « engagement libre », « Aucun crédit n'est attribué, et c'est tout à fait ok ») : c'est l'actif le plus précieux du produit ; F10 doit le protéger, pas l'effacer.

---

## 7. Plan de correction

| # | Correction | Prio | Effort | Fichiers |
|---|---|---|---|---|
| F1 | Guillemet de `class="gauge-row …"` | P0 | 1 ligne | `ui.cpp:41` |
| F2 | Ordre du `checked` conditionnel (2 blocs) | P0 | 4 lignes | `pages_main.cpp:260-267` |
| F3 | `Cache-Control` sur `/style.css` + `/favicon.svg` | P0 | 2 lignes | `lovemarket_esp32.ino:147-149` |
| F4 | Garde anti double-submit + `aria-live` sur les flashs | P0 | ~12 lignes | `ui.cpp` (renderPage/renderBarePage) |
| F7 | `.btn-sm` à 44 px, nav à 12 px | P1 | 3 lignes | `ui.cpp:666,377,422` |
| F6 | `--gris: #7a6a70` | P1 | 1 ligne | `ui.cpp:333` |
| F11 | `d'Alice`, dates relatives, accents des données | P1 | ~20 lignes | `pages_main.cpp`, `pages_partner.cpp`, `model.cpp`, `data.json` |
| F14 | `aria-label` du `<nav>` + `aria-current` | P1 | 3 lignes | `ui.cpp:286-301` |
| F9 | `<h1>` = titre de l'envie, `currentPath` réel, retour selon provenance | P1 | ~12 lignes | `pages_partner.cpp` |
| F5 | Remplacer `alert`/`confirm` par des états stylés | P1 | ~1 h | `pages_main.cpp`, `pages_partner.cpp`, `pages_admin.cpp` |
| F8 | Action primaire sur la carte de liste | P1 | ~30 min | `pages_partner.cpp`, `ui.cpp` |
| F12 | Auteur, heure relative, compteur, refresh | P1 | ~1 h | `pages_main.cpp` (pageMessages) |
| F13 | Phrase d'explication au login, `/logout` en POST | P1 | ~20 min | `pages_main.cpp`, `.ino:202` |
| F10 | Recadrage du vocabulaire points/jauges | P1 | décision produit | `ui.cpp`, `pages_main.cpp` |
| F15 | Manifest PWA + shell hors ligne | P2 | ~40 min | `.ino`, nouveau handler |
| F16/F17 | `prefers-reduced-motion`, repli `:has()` | P2 | 6 lignes | `ui.cpp` |
| F18/F19/F20 | Labels admin, sprite de vignettes, sessions persistées | P2 | variable | `pages_admin.cpp`, `ui.cpp`, `model.cpp` |

**Quick wins (une poignée de lignes, bénéfice sur tous les écrans)** : F1, F2, F3, F4, F6, F7, F14. À eux sept ils corrigent les couleurs des jauges, l'état de sélection des vignettes, la latence perçue, le double-tap, la lisibilité du texte explicatif, la taille des boutons principaux et la sémantique de la navigation.

**Ce qui demande une décision, pas du code** : F10 (garder « points » à somme nulle ou revenir au vocabulaire affectif de la V1) et F13 (quelle phrase explique le produit à un inconnu).

> Ce plan couvre la **première impression et la fluidité**. Les correctifs liés à la navigation, à l'architecture de l'information et au choix des composants sont dans la section 10.

---

## 8. Navigation et architecture de l'information

### 8.1 Inventaire des écrans (ordre réel des blocs)

| Route | Onglet nav | Blocs dans l'ordre | Accessible depuis | Nom utilisé pour y mener |
|---|---|---|---|---|
| `/login` | — | carte : titre, tagline, 2 profils, mot de passe | racine, session expirée | — |
| `/dashboard` | Accueil ✓ | flash → **« Depuis ta dernière visite »** → hero + CTA → **3 jauges** → vedette → envies du partenaire (3 max) → engagements (3 max) → inspiration du jour (3 idées) → pied « N moments partagés » | nav | « Accueil » |
| `/my-wishes` | Mes envies ✓ | titre + CTA → envies disponibles → envies acceptées par le partenaire → pied | nav | « Mes envies » |
| `/partner-wishes` | Ses envies ✓ | titre → envies à découvrir → envies que tu as acceptées | nav, badges | « Ses envies » |
| `/exchanges` | Échanges ✓ | titre → lien vers l'histoire → liste des envies acceptées | nav, badges | « Nos échanges », « Voir nos échanges → » |
| `/messages` | Messages ✓ | titre → fil → formulaire | nav, badge | « Messages » |
| `/history` | **aucun** | titre → liens accueil/échanges → liste des envies réalisées | **pied de page du dashboard, pied de « Mes envies », hint de « Nos échanges », retour d'une envie réalisée** | « Voir notre histoire », « Voir les moments déjà partagés → », « Notre histoire » |
| `/wishes/new` | (Mes envies) | titre → formulaire → 31 vignettes → intensité → date → option de suppression → 2 boutons | hero du dashboard, « Mes envies », chaque idée | « Ajouter une envie » |
| `/wishes/{id}` | **selon le retour** | retour → titre générique → carte (vignette, titre, chips, description, bénéficiaire, dates, actions) | toutes les listes, la vedette | « Voir le détail » |
| `/admin` | **aucun** | icône de la topbar (admin seul) | topbar | « Administration » |
| 404 | **aucun** | carte seule, sans nav ni topbar | lien cassé | — |

### 8.2 Matrice objet/état — où une même envie est visible

| État de l'envie | Dashboard | Mes envies | Ses envies | Échanges | Histoire | Ligne reconnaissable ? |
|---|---|---|---|---|---|---|
| `open` (à découvrir) | ✓ (vedette + liste partenaire) | ✓ « Envies disponibles » | ✓ « Envies à découvrir » | — | — | non |
| `accepted` (engagée) | ✓ « Nos engagements en cours » | ✓ « Envies acceptées par X » | ✓ « Envies que tu as acceptées » | ✓ | — | non |
| `completed` (réalisée) | compteur en pied de page | — | — | — | ✓ | non |

Une envie engagée apparaît donc dans **jusqu'à 4 écrans**, avec une ligne strictement identique (F21) : rien ne permet de savoir laquelle est « en cours » et laquelle est « à découvrir » sans ouvrir le détail.

### 8.3 Constats

**F21. Un seul composant de ligne pour quatre états — la cause principale du « je ne sais pas où j'en suis »** — critique pour l'intuitivité · tous les écrans de liste · ~40 lignes
- Preuve : `ui.cpp:235-242` — `wishListItem()` rend uniquement vignette + titre + `points-badge` + « Voir le détail » ; le commentaire du code l'assume (« seuls la vignette, le titre, les points et l'accès au détail restent visibles »). Appelé depuis `pages_main.cpp:143,158,207,220`, `pages_partner.cpp:74,86,216,240`. Les captures `compact_my:26-30`, `compact_exchanges:24-28` et `history8:24-28` sont **octet pour octet identiques** alors qu'elles décrivent des états différents (disponible / engagée / réalisée). **Observé.**
- Le vocabulaire visuel existe déjà et n'est pas utilisé : `statusChip()` (`pages_partner.cpp:15-20`) avec ses quatre classes `.status-open/-accepted/-completed/-cancelled` (`ui.cpp:484-488`) n'apparaît que sur la page détail.
- Impact : aucune des cinq questions qu'une ligne doit trancher n'a de réponse — quel état ? à qui le tour ? depuis quand ? que puis-je faire ? L'utilisateur ouvre le détail pour savoir s'il doit agir, et le referme : c'est exactement la sensation de « pas fluide » en navigation.
- Fix : contextualiser la ligne (statut + information clé + action), en réutilisant ce qui existe déjà.
  ```cpp
  // ui.cpp — ajouter la date qui compte et l'état, et rendre la ligne cliquable
  String wishListItem(const Wish& w, bool withAction) {
    return String("<li class=\"wish-list-item\"><a class=\"wish-row\" href=\"/wishes/") + esc(w.id) + "\">"
         + "<span class=\"wish-ico\">" + wishIcon(w.icon, w.category) + "</span>"
         + "<span class=\"wish-body\"><span class=\"wish-list-title\">" + esc(w.title) + "</span>"
         + "<span class=\"wish-sub\">" + statusChip(w) + relativeDateFR(w) + actorLine(w) + "</span></span>"
         + "<span class=\"chevron\" aria-hidden=\"true\">›</span></a>"
         + (withAction ? primaryActionFor(w) : "") + "</li>\n";
  }
  ```
  Où `actorLine()` répond « à qui le tour » : *open* → « pour X » ; *accepted* → « X se charge de… » ou « à toi de confirmer » ; *completed* → « réalisée le … par X ».

**F22. Le même objet dans 2 à 4 onglets** — haut · chaque session · moyen
- Preuve : matrice 8.2 ; `pages_main.cpp:213-224` (Mes envies §2), `pages_partner.cpp:80-90` (Ses envies §2), `pages_partner.cpp:212-217` (Échanges) listent les mêmes envies `accepted`. **Observé.**
- Fix : un seul domicile par état — « Nos échanges » devient la liste de référence des envies engagées ; « Mes envies » et « Ses envies » affichent un rappel compact (« 1 envie en cours → ») au lieu de relister.

**F23. L'album (« Notre histoire ») n'est pas dans la navigation** — haut · produit · faible
- Preuve : `ui.cpp:256-262` — les 5 emplacements sont Accueil, Mes envies, Ses envies, Échanges, Messages. `/history` n'est joignable que par trois pieds de page/liens discret(s) (`pages_main.cpp:185`, `pages_main.cpp:226`, `pages_partner.cpp:208`) et par le retour d'une envie réalisée (`pages_partner.cpp:106`). **Observé.**
- Impact : inversion de valeur. « Échanges » est une file de transit le plus souvent vide (`pages_partner.cpp:219` prévoit l'état vide « Aucun engagement en cours »), alors que l'histoire est le seul contenu qui s'accumule et qui donne une raison de revenir. Un onglet permanent est occupé par un état transitoire ; la récompense émotionnelle est un lien de pied de page en 11-13 px.
- Fix : remplacer l'onglet « Échanges » par « Notre histoire », et remonter les engagements en cours en section du dashboard (ils y sont déjà, `pages_main.cpp:149-162`).

**F24. Trois noms pour une même destination** — moyen · navigation · 3 lignes
- Preuve : « Voir notre histoire » (`pages_main.cpp:185`), « Voir les moments déjà partagés → » (`pages_main.cpp:226`, `pages_partner.cpp:208`), titre de la page « Notre histoire » (`pages_partner.cpp:230`). **Observé.**
- Fix : un seul nom partout (« Notre histoire »), identique au titre de la page et au futur onglet.

**F25. Aucun onglet actif sur le détail d'une envie réalisée** — moyen · écran clé · 2 lignes
- Preuve : `pages_partner.cpp:197` passe `backPath` comme `currentPath` ; pour une envie réalisée `backPath = "/history"` qui n'est pas dans la nav → `navClass()` (`ui.cpp:94-96`) ne renvoie jamais `nav-active`. Mesure : 0 occurrence de `nav-active` dans `detail_completed` et `legacy_detail`, 1 dans `detail_open_alice` et `detail_accepted_syl`. **Observé.**
- Fix : voir F9 — passer le chemin réel et faire correspondre l'onglet par statut.

**F26. Icônes de navigation genrées et à signification variable** — moyen · tous les écrans · 5 lignes
- Preuve : `ui.cpp:253-255` — `myWishesIcon = aliceConnected ? IC_LONG_HAIR_WOMAN : IC_BEARDED_MAN` et `partnerWishesIcon` l'inverse. Le même glyphe signifie donc « moi » ou « elle » selon la session ; visible dans les captures (`compact_my:48` vs `messages_alice:39`). Les deux silhouettes (`ui.cpp:110-113`) ne diffèrent que par quelques traits, rendus en 11 px (`ui.cpp:377`). **Observé.**
- Impact : l'icône ne peut pas servir de repère — sa signification change avec l'utilisateur connecté, et elle assigne un genre à chaque rôle.
- Fix : deux icônes stables et non genrées (un cœur pour « Mes envies », une étincelle/cadeau pour « Ses envies »), ou les initiales réelles des prénoms.

**F27. Le commentaire de moment ne peut plus être écrit** — haut · produit · ~30 lignes
- Preuve : le champ est persisté et chargé (`model.h:59`, `model.cpp:593` et `:952`) et affiché sur le détail (`pages_partner.cpp:186` : `« commentaire »`), mais **aucune route ni aucun formulaire ne permet de l'écrire** : `grep "moments\|/comment" lovemarket_esp32.ino` ne renvoie rien, alors que la V1 exposait `/moments/{}/comment` (documenté dans `RAPPORT_TESTS_ET_PARCOURS_UTILISATRICE.md:52,69`). **Observé.**
- Impact : la seule saisie personnelle de l'album a disparu du portage V2. La boucle se termine sur un moment qu'on ne peut plus raconter : c'est la perte de valeur émotionnelle la plus importante de l'audit.
- Fix : `POST /wishes/{}/comment` (réservé aux deux utilisateurs, après réalisation) + un textarea sur le détail `completed`, et l'afficher dans la ligne de l'histoire une fois F21 corrigé.

**F28. La comptabilité s'affiche au moment émotionnel** — moyen · confirmation · ~15 lignes
- Preuve : `pages_partner.cpp:34-54` (`exchangePreview`) et `:26-32` (`movementHtml`) rendent « À la validation : 8 points échangés. » puis les pastilles `Lui +8 · Elle −8 · Couple +80`, placées à côté du bouton « Oui, c'est fait ! » (`pages_partner.cpp:164-168`) et répétées sur le détail réalisé (`:190-192`, visible dans `detail_completed:34-35`). Seul l'auteur les voit (`if (iAmAuthor)`) : le réalisateur confirme à l'aveugle. **Observé.**
- Impact : au moment de valider un moment partagé, l'écran solde un compte — avec un nombre négatif pour l'un des deux. C'est le composant le plus dissonant du produit.
- Fix : sur l'écran de confirmation, une phrase (« +8 pour vous deux ») ; les deltas détaillés vont dans « Notre histoire » ou l'admin. Et les montrer aux deux, ou à aucun.

**F29. La « vedette » duplique la liste du dashboard** — bas · dashboard · 3 lignes
- Preuve : `pages_main.cpp:124` choisit `partnerOpen.back()` (la plus ancienne), alors que la liste juste en dessous affiche `partnerOpen[0..2]` (`pages_main.cpp:140-144`). Avec 1 à 3 envies ouvertes, **la même envie est rendue deux fois sur le même écran**. **Observé (code).**
- Fix : exclure la vedette de la liste, ou ne l'afficher qu'au-delà de 3 envies.

**F30. La jauge « Notre Couple » sature après deux envies** — moyen · produit · décision
- Preuve : `coupleProgressionHint()` (`ui.cpp:50-64`) avec le coefficient par défaut rend « Chaque point échangé ajoute 10 % » ; `detail_completed:35` montre `Couple +80` pour une seule envie de 8 points. Le dashboard affiche donc 0 % puis 80 % puis 100 %. **Observé.**
- Impact : une progression qui atteint 100 % au deuxième échange ne motive plus rien ; le nombre n'a pas le temps de devenir un repère de couple.
- Fix : coefficient adapté à l'échelle réelle (1 point = 1 à 2 %), ou une progression non plafonnée (« 12 moments partagés ») plutôt qu'un pourcentage.

**F31. La page « Notre histoire » promet trois choses, en montre une** — bas · album · 5 lignes
- Preuve : `pages_partner.cpp:231` — « Les moments réalisés, **les points échangés** et **la progression de notre Couple** », puis la page ne rend que des lignes `wishListItem` (`:235-242`) : aucun point, aucune progression. **Observé.**
- Fix : soit afficher le total échangé et la progression en tête, soit corriger le sous-titre.

**F32. Trois horodatages empilés en paragraphes** — bas · page détail · 10 lignes
- Preuve : `pages_partner.cpp:145-148` → « Publiée le … », « Acceptée le … », « Terminée le … » en `.hint` séparés (`detail_completed:31-33`), chacun au format brut `28/11/2026 23:43`. **Observé.**
- Fix : une seule ligne pertinente au contexte (« Réalisée il y a 2 jours »), le reste en `title` ou dans un petit fil vertical.

**F33. La 404 abandonne la navigation** — bas · lien cassé · 3 lignes
- Preuve : `pages_main.cpp:304-311` utilise `renderBarePage` → ni topbar ni nav basse (`detail_missing`, `gone` : 589 octets). **Observé.**
- Fix : rendre la 404 dans le layout quand une session existe ; l'utilisateur garde ses 5 onglets au lieu de devoir repartir de l'URL.

---

## 9. Choix des composants

Inventaire des composants réellement utilisés, avec le verdict pour chacun.

| Composant | Où | Verdict | Recommandation |
|---|---|---|---|
| `<input type="range" min=1 max=10>` + `<output>` pour l'intensité | `pages_main.cpp:273-276` | ✗ mauvais choix | Un curseur est imprécis au doigt, masque l'échelle et réduit une envie à un nombre. La V1 utilisait des pastilles nommées (« ♥ 1 · petite envie », « ♥ 3 · envie importante » — `RAPPORT…md:63`) : 4 à 5 pastilles libellées disent la même chose, plus vite, et dans le bon registre |
| Grille de 31 radios de vignettes, toujours dépliée | `pages_main.cpp:259-269` | ✗ disproportion | Champ décoratif qui occupe l'essentiel des 21 Ko de la page, sans retour de sélection (F2 + `:has()`). Le replier derrière « Choisir une vignette », ou 8 proposées + « plus », ou un tirage aléatoire par défaut |
| `<select>` pour la catégorie | `pages_main.cpp:256`, `ui.cpp:79-89` | ✓ correct | Natif sur mobile, options gérées dans l'admin. Garder |
| Texte libre pour la date souhaitée | `pages_main.cpp:278` | ✓ choix produit juste | Évite la pression d'une date — cohérent avec « sans obligation ». À garder et à assumer dans le hint |
| Case « Supprimer l'envie quand elle est réalisée » + hint sur les points | `pages_main.cpp:281-284` | ✗ mal placé | Réglage de gestion dans un formulaire émotionnel. Le déplacer dans le détail/paramètres, ou suppression par défaut avec « annuler » après réalisation |
| Bouton `.btn-sm` « Voir le détail » dans chaque ligne | `ui.cpp:240` | ✗ | La ligne entière doit être le lien (avec chevron) : cible plus grande, moins de bruit, un seul objet cliquable |
| `points-badge` « 8 points » comme seule méta de ligne | `ui.cpp:30-35` | ✗ emphase | C'est l'élément le plus visible après le titre : il installe la lecture comptable. Le remplacer par le cœur de la V1, ou le sortir des listes au profit de l'état (F21) |
| Panneau de 3 jauges + légendes | `ui.cpp:66-74`, `:69-71` | ✗ trop pour un accueil | Chaque jauge exige une légende plus longue que son libellé ; « Lui »/« Elle » sont genrés et les prénoms sont codés en dur (« de Sylvain », « d'Alice ») alors qu'ils sont modifiables dans l'admin. Une seule jauge « Notre Couple » + une ligne d'équilibre avec les prénoms suffit sur l'accueil ; le détail va dans l'histoire |
| Pastilles `history-movements` (`Lui +8 · Elle −8`) | `ui.cpp:630-631`, `pages_partner.cpp:26-32` | ✗ | Comptabilité au moment émotionnel (F28). Une phrase, ou rien ici |
| `status` chips (4 états, couleurs distinctes) | `pages_partner.cpp:15-20`, `ui.cpp:484-488` | ✓ bon composant, **sous-employé** | Existe et n'est utilisé que sur le détail : à réutiliser dans toutes les listes (F21) |
| `confirm()` / `alert()` natifs | `pages_main.cpp:35`, `pages_partner.cpp:155,159,176,181`, `pages_admin.cpp:120` | ✗ | Voir F5 : état de confirmation maison, dans la palette du produit |
| Bandeau « Depuis ta dernière visite » | `pages_main.cpp:84-104` | ✓✓ excellent | Le bon substitut au push. Le rendre plus visible (juste sous le hero) et y ajouter les messages non lus |
| Cartes `mini-card` d'idées + « Utiliser cette idée » | `pages_main.cpp:177-179` | ✓ bon principe | Le pré-remplissage par `?idea=N` (`pages_main.cpp:239-242`) est la meilleure idée de l'app. Remonter le bouton à 44 px (F7) |
| Carte « vedette » | `pages_main.cpp:125-130` | ~ | Bonne intention, mais duplique la liste (F29) et n'offre que « Voir le détail » |
| Bulles de messages `msg-me` / `msg-them` | `pages_partner.cpp:265-268` | ~ | Le code couleur suffit à deux, mais pas d'auteur, heure brute en 11 px, aucun rafraîchissement (F12) |
| Fil d'horodatage en `.hint` empilés | `pages_partner.cpp:145-148` | ✗ | Voir F32 |
| États vides rédigés | `pages_main.cpp:136,151,210,223`, `pages_partner.cpp:77,89,219,243,270` | ✓✓ | Chaleureux et utiles. Le seul point à ajouter : une action (« Accepte une envie depuis Ses envies » n'existe que dans Échanges — le généraliser) |
| Tableau `<table>` des réglages admin | `admin_gauges:62-67` | ~ | Correct pour de l'admin, mais les 4 champs `number` du tableau n'ont pas de label associé (F18) et les intitulés sont « Lui initial »/« Elle initial » |
| Page 404 hors layout | `pages_main.cpp:304-311` | ✗ | Voir F33 |

**Lecture d'ensemble** : les composants d'émotion (états vides, bandeau de reprise, banque d'idées, vignettes) sont bien choisis ; ce sont les composants de **pilotage** (jauges, pastilles de deltas, curseur de points, badge « N points ») qui sont sur-développés et placés aux endroits les plus visibles. L'app montre sa comptabilité avant son contenu humain — c'est ce qui donne l'impression d'un tableau de bord plutôt que d'un carnet.

---

## 10. Correctifs issus de l'audit navigation/composants

| # | Correction | Prio | Effort | Fichiers |
|---|---|---|---|---|
| F21 | Ligne de liste contextualisée : état + date relative + « à qui le tour » + ligne cliquable | P0 | ~1 h | `ui.cpp:235`, `pages_partner.cpp:15` |
| F27 | Route + formulaire pour écrire le commentaire de moment | P0 | ~45 min | `lovemarket_esp32.ino`, `pages_partner.cpp:186`, `model.cpp` |
| F23 | Onglet « Échanges » → « Notre histoire » | P1 | ~15 min | `ui.cpp:256-262` |
| F25 | (déjà traité par F9 au §7) `currentPath` réel → onglet actif cohérent | P1 | — | `pages_partner.cpp:197` |
| F26 | Icônes de nav stables et non genrées | P1 | 5 lignes | `ui.cpp:110-113,253-255` |
| F22 | Un seul domicile par état (rappel compact ailleurs) | P1 | ~30 min | `pages_main.cpp:213-224`, `pages_partner.cpp:80-90` |
| F28 | Deltas de jauges retirés de l'écran de confirmation | P1 | ~15 lignes | `pages_partner.cpp:34-54,164` |
| F24 | Un seul nom pour `/history` partout | P1 | 3 lignes | `pages_main.cpp:185,226`, `pages_partner.cpp:208` |
| Intensité | Curseur 1-10 → pastilles libellées | P1 | ~30 min | `pages_main.cpp:272-277` |
| F30 | Coefficient de progression « Notre Couple » | P1 | décision | `ui.cpp:50-64`, admin |
| Vignettes | Grille de 31 repliée / allégée | P2 | ~20 min | `pages_main.cpp:259-269` |
| F29/F31/F32/F33 | Vedette dédupliquée, sous-titre de l'histoire juste, dates regroupées, 404 dans le layout | P2 | ~40 min | `pages_main.cpp:124,304`, `pages_partner.cpp:145-148,231` |

Les trois premiers (F21, F27, F23) changent ce que l'utilisateur **comprend** en naviguant ; les correctifs P0 de la première partie (F1-F4) changent ce qu'il **ressent** en termes de réactivité. Les deux ensembles sont indépendants et peuvent être menés en parallèle.

---

## 11. Re-audit

Après application des P0 : relancer la suite de tests pour régénérer les captures, puis

```bash
python ux_scan.py <captures> love-Market/lovemarket_esp32 --min-severity MEDIUM
```

Attendu : `CRITICAL` passe de 150 à 0 (F1, F2), `S-NO-CACHE` et `S-NO-LIVE-REGION` disparaissent (F3, F4), `H-NO-SUBMIT-GUARD` tombe à 0. Vérifier ensuite à la main, sur la carte réelle : (a) les trois jauges ont des dégradés distincts, (b) la vignette choisie reste cochée en édition, (c) le deuxième chargement d'un écran est visiblement plus rapide que le premier (en-tête `Cache-Control` présent dans `curl -I`), (d) un double tap sur « Publier mon envie » ne crée qu'une envie.

Après application des correctifs navigation/composants (§10), re-vérifier sur les captures régénérées : (e) chaque ligne de liste affiche son état et « à qui le tour » — les blocs de `compact_my`, `compact_exchanges` et `history8` ne doivent plus être identiques ; (f) un onglet est actif sur **toutes** les captures (`grep -c nav-active` ≥ 1 partout, y compris `detail_completed` et `legacy_detail`) ; (g) « Notre histoire » est joignable en un geste depuis n'importe quel écran ; (h) un moment réalisé peut recevoir un commentaire et celui-ci réapparaît après rechargement ; (i) l'écran de confirmation ne contient plus de nombre négatif.
