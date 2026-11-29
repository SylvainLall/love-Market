#pragma once
#include <Arduino.h>
#include "model.h"

// Rendu des pages V2 (équivalent des vues EJS)
String pageLogin(const String& error);
String pageHome(User& user, const String& error, const String& success); // accueil chaleureux
String pageMyWishes(User& user);
String pageWishForm(User& user, Wish* wish, int ideaIndex = -1); // wish = nullptr pour une création ; ideaIndex pré-remplit depuis la banque d'inspiration
String pagePartnerWishes(User& user);
String pageWishDetail(User& user, const Wish& wish);
String pageExchanges(User& user);
String pageMessages(User& user); // messagerie du couple : fil unique à deux voix
String pageHistory(User& user);
String pageAdmin(User& user, const String& importStatus);
String page404();
