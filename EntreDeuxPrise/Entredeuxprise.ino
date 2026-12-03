//Entredeuxprise,sonde autonome se croyant dans star trek

//Test d'une équipe d'ia simple avec chacun un caractère
//Test la génération de texte absurde automatique sur esp32 S3
//Ordre moniteur série:  
// -go             -> la sonde part explorer une page au hasard
// -dechargement   -> la soute est videe en texte brut
// -aide           -> rappel des commandes.


#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>


//connection internet

const char* WIFI_NOM          = "NOM_DE_VOTRE_WIFI";
const char* WIFI_MOT_DE_PASSE = "VOTRE_MOT_DE_PASSE";

//Quantité que la soute à droit
const int SOUTE_PLACES = 20;

//Temps minimum entre deux explorations
const unsigned long PAUSE_ENTRE_EXPLORATIONS_MS = 5000;

//Petite pause entre deux repliques
const unsigned long PAUSE_REPLIQUE_MS = 450;

// Afficher la "pensee" de chaque cerveau pour Kalen.
const bool AFFICHER_CERVEAUX = true;

// Adresse exploree : une page au hasard de Wikipedia en francais,
const char* ADRESSE_EXPLORATION =
  "https://fr.wikipedia.org/w/api.php?action=query&format=json&formatversion=2"
  "&generator=random&grnnamespace=0&prop=extracts|info&inprop=url"
  "&exintro=1&explaintext=1&exsentences=3";


const char* IDENTITE_SONDE =
  "Entredeuxprise-demo/1.0 (sonde ESP32 personnelle, lecture seule, "
  "une page a la fois)";



//  La soute du vaisseau
struct Trouvaille {
  String titre;     
  String resume;    
  String adresse;   
  String date;      
  String verdict;   
};

Trouvaille soute[SOUTE_PLACES];
int nombreDansSoute = 0;
int numeroExploration = 0;            
unsigned long derniereExploration = 0;
String ligneTapee = "";               



// L'equipage de l'entredeuxprise 
// Après 2 bieres, l'inspiration vient

// [KIRK - commandant] donne l'ordre de depart
const char* KIRK_ORDRE[] = {
  "Monsieur Sulu, un cap au hasard. L'inconnu ne va pas s'explorer tout seul.",
  "En avant ! Exploration numero {X}. Que l'espace nous surprenne.",
  "Equipage, a vos postes. Je sens qu'il y a quelque chose la-dehors.",
  "Allons voir ce que la galaxie nous cache aujourd'hui.",
  "Distorsion 2. Non, 3. Faisons bonne impression."
};

// [SULU - pilote] choisit un cap
const char* SULU_CAP[] = {
  "Cap aleatoire verrouille, capitaine. Je ne sais pas ou l'on va, et c'est ca qui est beau.",
  "Trajectoire calculee au hasard. Accrochez-vous.",
  "J'ai ferme les yeux et pointe la carte, capitaine. Cap fixe.",
  "Nous quittons l'orbite. Destination : surprise."
};

// [CHEKOV - navigateur] et ses inventions russes
const char* CHEKOV_BLAGUE[] = {
  "Le hasard, capitaine, c'est une invention russe. Une tres vieille.",
  "Coordonnees {X}-{N}-alpha. Enfin, a peu pres.",
  "Vitesse nominale ! Ce moteur, c'est mon oncle a Saint-Petersbourg qui l'a imagine.",
  "Je detecte un signal ! Ah non, c'est le grille-pain de Monsieur Scott."
};

// [UHURA - communication] capte le signal, elle chiante dans la série en fait
const char* UHURA_SIGNAL[] = {
  "Je capte une transmission, capitaine. Elle s'appelle : \"{T}\".",
  "Frequences ouvertes. Le signal porte un nom : \"{T}\".",
  "Message recu, propre et lisible. Sujet : \"{T}\".",
  "Capitaine, quelqu'un nous parle depuis \"{T}\"."
};

// KIRK - voit un phenomene spatial partout pas le plus intelligent du lot mais au moins il a la direction
const char* KIRK_PHENOMENE[] = {
  "\"{T}\"... Une planete inconnue, messieurs. Notez l'heure, c'est historique.",
  "Je le savais ! \"{T}\" est une anomalie spatiale. Peut-etre meme un trou de ver.",
  "\"{T}\". Une civilisation entiere, cachee au fond du secteur. Fascinant.",
  "Une nebuleuse nommee \"{T}\". Je propose de lui donner mon nom.",
  "\"{T}\"... Cela ressemble a un piege. Ou a une invitation. Souvent c'est pareil."
};

// KIRK - quand le sujet parle vraiment d'astronomie
const char* KIRK_ASTRO[] = {
  "Alerte jaune ! \"{T}\" parle VRAIMENT d'espace. Pour une fois, j'avais raison.",
  "Messieurs, \"{T}\" ! Un vrai sujet d'astronomie. Spock, n'ajoutez rien."
};

// KIRK - quand son neurone dit "calme" 
const char* KIRK_CALME[] = {
  "\"{T}\". Bon. Ce n'est pas tous les jours la conquete de l'espace.",
  "Notez \"{T}\" dans le journal de bord, Spock. Sans majuscules.",
  "\"{T}\"... Je garde mon enthousiasme pour la prochaine planete."
};

// SPOCK - remet les faits a plat
const char* SPOCK_FAITS[] = {
  "Capitaine, il s'agit d'une page de l'encyclopedie Wikipedia intitulee \"{T}\". Resume de {N} caracteres. Aucune planete.",
  "Rectification : ce n'est pas un phenomene spatial, c'est un article. {N} caracteres de texte, parfaitement lisibles.",
  "Les capteurs indiquent un document texte, pas un astre. Titre : \"{T}\". Logique elementaire.",
  "Fascinant. Mais c'est une page web, capitaine. Elle ne tourne autour de rien."
};

// SPOCK - quand le sujet parle vraiment d'astronomie
const char* SPOCK_ASTRO[] = {
  "Je constate que, statistiquement, le capitaine devait finir par tomber juste.",
  "C'est bien un sujet astronomique. Mais nous le lisons, nous n'y allons pas."
};

// MCCOY -  tacle Spock son passe temps favoris, d'ailleur a t'il soigné quelqu'un dans la série ?
const char* MCCOY_PIQUE[] = {
  "Bon sang, Spock, vous etes capable de rendre une supernova ennuyeuse !",
  "Je suis medecin, pas bibliothecaire ! Mais meme moi je trouve ca plus drole que vous, Spock.",
  "Spock, si on vous montrait un coucher de soleil, vous compteriez les photons.",
  "Il a des oreilles pointues ET un avis sur tout. La nature est injuste.",
  "Laissez rever le capitaine, Spock. Vous, vous avez deja un ordinateur a la place du coeur.",
  "Encore {N} caracteres ? Je vais devoir prescrire une sieste a tout l'equipage."
};

// MCCOY - quand son neurone dit "pas agace"
const char* MCCOY_CALME[] = {
  "Pour une fois, je n'ai rien a redire. Profitez-en, ca ne durera pas.",
  "Hmm. Interessant. Ne le repetez pas a Spock.",
  "Je suis medecin, pas critique litteraire. Mais ce n'est pas mal."
};

// SPOCK - repond parfois a McCoy
const char* SPOCK_REPONSE[] = {
  "Docteur, votre remarque est emotionnelle. Je la note quand meme.",
  "Je compte les photons parce que quelqu'un doit le faire, docteur.",
  "Interessant. Le docteur manifeste encore un exces d'humanite."
};

// SCOTTY - range dans la soute , il aime sa soute
const char* SCOTTY_RANGE[] = {
  "Trouvaille rangee en soute, capitaine. Place {S} sur {M}.",
  "C'est dans la soute ! {S} sur {M}. Elle tient bon, ma belle.",
  "Rangee avec soin, emplacement {S}/{M}. Je ne fais pas de miracles, mais presque."
};

// SCOTTY - quand la soute est presque pleine
const char* SCOTTY_PRESQUE_PLEIN[] = {
  "Capitaine, la soute commence a deborder ({S}/{M}). Pensez au dechargement !",
  "Encore un peu et les cloisons vont ceder ! {S}/{M}. Tapez dechargement, je vous en prie."
};

// [KIRK -  en cas de probleme de liaison (Wi-Fi ou internet)
const char* KIRK_PANNE[] = {
  "Tempete ionique ! Nous avons perdu le contact.",
  "Le signal s'eteint... Un champ de brouillage, sans doute klingon. Enfin, quelque chose.",
  "Silence radio total. Je n'aime pas ca du tout."
};

//                LE RESEAU DE NEURONES : les 7 débiles

// Les 5 capteurs de la sonde (toujours entre 0 et 1)
struct Capteurs {
  float espace;    // 1 si la page parle d'astronomie, sinon 0
  float longueur;  // longueur du resume : 0 = tres court, 1 = tres long
  float soute;     // remplissage de la soute : 0 = vide, 1 = pleine
  float hasard;    // humeur du jour, tiree au hasard entre 0 et 1
  float lenteur;   // temps de reponse d'internet : 0 = rapide, 1 = tres lent
};

// ----- Un cerveau
struct Cerveau {
  const char* nom;
  float poidsEspace, poidsLongueur, poidsSoute, poidsHasard, poidsLenteur;
  float biais;
};

//                     nom      espace longueur soute hasard lenteur  biais

// [KIRK - cerveau commandant]

const Cerveau CERVEAU_KIRK   = {"Kirk",   3.0,  0.5,  -1.0,  2.0,  0.0,  -1.5};

// [SPOCK - cerveau scientifique]

const Cerveau CERVEAU_SPOCK  = {"Spock",  2.0,  2.5,   0.0,  0.2,  0.0,  -2.0};

// [MCCOY - cerveau medecin]

const Cerveau CERVEAU_MCCOY  = {"McCoy", -1.0,  1.5,   0.5,  2.5,  2.0,  -1.2};

// [UHURA - cerveau communication] 

const Cerveau CERVEAU_UHURA  = {"Uhura",  0.0,  0.0,   0.0,  0.5,  -5.0,  2.5};

// [SCOTTY - cerveau ingenieur]

const Cerveau CERVEAU_SCOTTY = {"Scotty", 0.0,  0.0,   8.0,  0.0,  0.0,  -6.0};

// [SULU - cerveau pilote]

const Cerveau CERVEAU_SULU   = {"Sulu",   0.0,  0.0,  -1.5,  3.0,  0.0,  -0.5};

// [CHEKOV - cerveau navigateur] 

const Cerveau CERVEAU_CHEKOV = {"Chekov", 0.5,  0.0,   0.0,  2.0,  0.0,   0.0};


//                 PRISE DE DECISION EN EQUIPE : le conseil de bord ou la dispute de bord


const float VOIX_KIRK   = 2.0;   
const float VOIX_SPOCK  = 1.5;   
const float VOIX_MCCOY  = 1.0;
const float VOIX_UHURA  = 1.0;
const float VOIX_SCOTTY = 0.5;   
const float VOIX_SULU   = 0.5;
const float VOIX_CHEKOV = 0.5;


const float SEUIL_DECISION = 0.50;

float sigmoide(float x) {
  return 1.0 / (1.0 + exp(-x));
}


float penser(const Cerveau& c, const Capteurs& k) {
  float total = c.biais
              + k.espace   * c.poidsEspace
              + k.longueur * c.poidsLongueur
              + k.soute    * c.poidsSoute
              + k.hasard   * c.poidsHasard
              + k.lenteur  * c.poidsLenteur;
  float decision = sigmoide(total);

  // Affichage  cerveau 
  if (AFFICHER_CERVEAUX) {
    Serial.printf("         ( cerveau %-6s : somme %+.2f -> sigmoide %.2f )\n",
                  c.nom, total, decision);
  }
  return decision;
}

// Choisir une replique au hasard dans une liste
#define AU_HASARD(liste) liste[random(sizeof(liste) / sizeof(liste[0]))]

// Remplacer {T}, {N}, {S}, {M}, {X} par les vraies valeurs
String remplir(String texte, const String& titre = "", int nbCaracteres = 0) {
  texte.replace("{T}", titre);
  texte.replace("{N}", String(nbCaracteres));
  texte.replace("{S}", String(nombreDansSoute));
  texte.replace("{M}", String(SOUTE_PLACES));
  texte.replace("{X}", String(numeroExploration));
  return texte;
}

// Transformer 0.734 en "73" (pourcentage arrondi)
String pourcent(float valeur) {
  return String((int)(valeur * 100 + 0.5));
}

// Un membre d'equipage parle : "Kirk   : bonjour"
void dire(const char* qui, const String& texte) {
  String nom = qui;
  while (nom.length() < 7) nom += ' ';   
  Serial.print(nom);
  Serial.print(": ");
  Serial.println(texte);
  if (PAUSE_REPLIQUE_MS > 0) delay(PAUSE_REPLIQUE_MS);
}

// Afficher un long texte en lignes de 72 caracteres environ
void afficherEnLignes(const String& texte, const char* marge) {
  int debut = 0;
  int longueur = texte.length();
  while (debut < longueur) {
    int fin = debut + 72;
    if (fin >= longueur) {
      fin = longueur;
    } else {
      int espace = texte.lastIndexOf(' ', fin);   
      if (espace > debut) fin = espace;
    }
    String morceau = texte.substring(debut, fin);
    morceau.trim();
    Serial.print(marge);
    Serial.println(morceau);
    debut = fin + 1;
  }
}

// Date et heure 
String dateMaintenant() {
  struct tm t;
  if (getLocalTime(&t, 0)) {
    char texte[24];
    strftime(texte, sizeof(texte), "%d/%m/%Y %H:%M", &t);
    return String(texte);
  }
  return "date inconnue (" + String(millis() / 60000) + " min apres allumage)";
}

// Est-ce que le texte parle d'astronomie ?
bool parleEspace(String texte) {
  texte.toLowerCase();
  const char* mots[] = {"etoile", "étoile", "planete", "planète", "galaxie",
                        "asteroide", "astéroïde", "comete", "comète",
                        "nebuleuse", "nébuleuse", "astronom", "spatial",
                        "satellite", "orbite", "constellation"};
  for (const char* mot : mots) {
    if (texte.indexOf(mot) >= 0) return true;
  }
  return false;
}



//  Lire  (format JSON)

void ajouterUnicode(String& sortie, uint32_t code) {
  char b[5] = {0};
  if (code < 0x80) { b[0] = code; }
  else if (code < 0x800) { b[0] = 0xC0 | (code >> 6); b[1] = 0x80 | (code & 0x3F); }
  else if (code < 0x10000) { b[0] = 0xE0 | (code >> 12); b[1] = 0x80 | ((code >> 6) & 0x3F); b[2] = 0x80 | (code & 0x3F); }
  else { b[0] = 0xF0 | (code >> 18); b[1] = 0x80 | ((code >> 12) & 0x3F); b[2] = 0x80 | ((code >> 6) & 0x3F); b[3] = 0x80 | (code & 0x3F); }
  sortie += b;
}

String lireChamp(const String& json, const char* cle) {
  String motif = String("\"") + cle + "\":\"";
  int debut = json.indexOf(motif);
  if (debut < 0) return "";
  debut += motif.length();

  String sortie = "";
  for (int i = debut; i < (int)json.length(); i++) {
    char c = json[i];
    if (c == '"') break;                        
    if (c != '\\') { sortie += c; continue; }   
    i++;                                        
    if (i >= (int)json.length()) break;
    char s = json[i];
    if (s == 'n' || s == 't' || s == 'r') sortie += ' ';
    else if (s == 'u' && i + 4 < (int)json.length()) {
      uint32_t code = strtoul(json.substring(i + 1, i + 5).c_str(), nullptr, 16);
      i += 4;
      // caractere emoji etc...
      if (code >= 0xD800 && code <= 0xDBFF && i + 6 < (int)json.length() && json[i + 1] == '\\' && json[i + 2] == 'u') {
        uint32_t bas = strtoul(json.substring(i + 3, i + 7).c_str(), nullptr, 16);
        code = 0x10000 + ((code - 0xD800) << 10) + (bas - 0xDC00);
        i += 6;
      }
      ajouterUnicode(sortie, code);
    }
    else sortie += s;                           // \" \\ \/
  }
  return sortie;
}


//  Connexion au Wi-Fi


bool connecterWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;

  dire("Uhura", "Ouverture des frequences vers la base \"" + String(WIFI_NOM) + "\"...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOM, WIFI_MOT_DE_PASSE);

  unsigned long debut = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - debut < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    dire("Kirk", AU_HASARD(KIRK_PANNE));
    dire("Spock", "Capitaine, le Wi-Fi ne repond pas. Verifiez le nom et le mot de passe dans la zone \"connection internet\" du programme.");
    dire("McCoy", "Bon sang, Spock, meme mon tricordeur trouve un Wi-Fi plus vite que vous !");
    return false;
  }

  dire("Uhura", "Liaison etablie, capitaine. Adresse de bord : " + WiFi.localIP().toString());
  // Mettre l'horloge de bord a l'heure 
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
  return true;
}



//  Commande "go"


void explorer() {
  
  if (derniereExploration != 0 && millis() - derniereExploration < PAUSE_ENTRE_EXPLORATIONS_MS) {
    dire("Spock", "Capitaine, les moteurs refroidissent. Patientez quelques secondes, c'est logique.");
    return;
  }

  // Soute pleine ?
  if (nombreDansSoute >= SOUTE_PLACES) {
    dire("Scotty", "Capitaine, la soute est pleine a craquer ! Je ne peux plus rien embarquer.");
    dire("Scotty", "Tapez dechargement, sinon on va devoir jeter McCoy par le sas.");
    dire("McCoy", "Je vous ai entendu, Scotty !");
    return;
  }

  derniereExploration = millis();
  numeroExploration++;

  Serial.println();
  Serial.println("------------------------------------------------------------");
  Serial.println("   EXPLORATION " + String(numeroExploration) + "   -   " + dateMaintenant());
  Serial.println("------------------------------------------------------------");

  // Les capteurs
  Capteurs capteurs;
  capteurs.espace = 0;
  capteurs.longueur = 0;
  capteurs.soute = (float)nombreDansSoute / SOUTE_PLACES;
  capteurs.hasard = random(1000) / 1000.0;
  capteurs.lenteur = 0;

  dire("Kirk", remplir(AU_HASARD(KIRK_ORDRE)));
  if (!connecterWifi()) return;

  // Sulu :la vitesse de distorsion (1 a 9)
  float audace = penser(CERVEAU_SULU, capteurs);
  int distorsion = 1 + (int)(audace * 8);
  dire("Sulu", remplir(AU_HASARD(SULU_CAP)) + " Distorsion " + String(distorsion) + ".");

  // Chekov : s'il est tres confiant, il ressort ses inventions russes
  float confiance = penser(CERVEAU_CHEKOV, capteurs);
  if (confiance > 0.75) dire("Chekov", remplir(AU_HASARD(CHEKOV_BLAGUE), "", random(100, 999)));
  else dire("Chekov", "Cap confirme, capitaine. Je suis sur a " + pourcent(confiance) + " %.");

  // page au hasard
  WiFiClientSecure client;
  client.setInsecure();   
  HTTPClient http;
  http.setUserAgent(IDENTITE_SONDE);
  http.setTimeout(10000);

  String reponse = "";
  int code = -1;
  unsigned long chrono = millis();
  if (http.begin(client, ADRESSE_EXPLORATION)) {
    code = http.GET();
    if (code == 200) reponse = http.getString();
    http.end();
  }
  unsigned long dureeMs = millis() - chrono;

  if (code != 200 || reponse.length() == 0) {
    dire("Kirk", AU_HASARD(KIRK_PANNE));
    dire("Spock", "Les faits, capitaine : le site a repondu avec le code " + String(code) + ". Rien a voir avec des Klingons.");
    dire("McCoy", "Il dit ca, mais il a quand meme verifie sous son siege.");
    numeroExploration--;   // cette tentative ne compte pas
    return;
  }

  String titre = lireChamp(reponse, "title");
  String resume = lireChamp(reponse, "extract");
  String adresse = lireChamp(reponse, "fullurl");
  if (titre.length() == 0) titre = "Objet non identifie";
  if (resume.length() == 0) resume = "(pas de resume disponible)";
  int nb = resume.length();

  // Les capteurs, maintenant que la page est arrivee
  capteurs.espace = parleEspace(titre + " " + resume) ? 1.0 : 0.0;
  capteurs.longueur = min(nb / 600.0, 1.0);        
  capteurs.lenteur = min(dureeMs / 5000.0, 1.0);   

  // L'equipage discute et se dispute

  // Uhura : clarte du signal
  float clarte = penser(CERVEAU_UHURA, capteurs);
  dire("Uhura", remplir(AU_HASARD(UHURA_SIGNAL), titre, nb) + " Clarte du signal : " + pourcent(clarte) + " %.");

  // Kirk : enthousiasme
  float enthousiasme = penser(CERVEAU_KIRK, capteurs);
  if (enthousiasme < 0.4) dire("Kirk", remplir(AU_HASARD(KIRK_CALME), titre, nb));
  else if (capteurs.espace > 0.5) dire("Kirk", remplir(AU_HASARD(KIRK_ASTRO), titre, nb));
  else dire("Kirk", remplir(AU_HASARD(KIRK_PHENOMENE), titre, nb));

  // Spock : interet scientifique 
  float interet = penser(CERVEAU_SPOCK, capteurs);
  if (capteurs.espace > 0.5) dire("Spock", remplir(AU_HASARD(SPOCK_ASTRO), titre, nb));
  else dire("Spock", remplir(AU_HASARD(SPOCK_FAITS), titre, nb));
  dire("Spock", "Interet scientifique estime : " + pourcent(interet) + " %.");

  // McCoy : agacement
  float agacement = penser(CERVEAU_MCCOY, capteurs);
  if (agacement > 0.5) {
    dire("McCoy", remplir(AU_HASARD(MCCOY_PIQUE), titre, nb));
    if (random(2) == 0) dire("Spock", AU_HASARD(SPOCK_REPONSE));   // une fois sur deux
  } else {
    dire("McCoy", AU_HASARD(MCCOY_CALME));
  }

  // Scotty : inquietude pour la soute (avec cette trouvaille en plus ^^)
  capteurs.soute = (float)(nombreDansSoute + 1) / SOUTE_PLACES;
  float inquietude = penser(CERVEAU_SCOTTY, capteurs);

  // Conseil de bord : vote de l'equipage
  float sommeVotes = enthousiasme       * VOIX_KIRK
                   + interet            * VOIX_SPOCK
                   + (1.0 - agacement)  * VOIX_MCCOY
                   + clarte             * VOIX_UHURA
                   + (1.0 - inquietude) * VOIX_SCOTTY
                   + audace             * VOIX_SULU
                   + confiance          * VOIX_CHEKOV;
  float totalVoix = VOIX_KIRK + VOIX_SPOCK + VOIX_MCCOY + VOIX_UHURA
                  + VOIX_SCOTTY + VOIX_SULU + VOIX_CHEKOV;
  float note = (totalVoix > 0) ? sommeVotes / totalVoix : 0;
  bool remarquable = (note >= SEUIL_DECISION);
  String verdict = remarquable ? "REMARQUABLE" : "ordinaire";

  if (AFFICHER_CERVEAUX) {
    Serial.printf("         ( conseil de bord : note %.2f, seuil %.2f )\n", note, SEUIL_DECISION);
  }
  if (remarquable) {
    dire("Kirk", "Le conseil a vote : trouvaille REMARQUABLE, a " + pourcent(note) + " %. Champagne synthetique pour tout le monde !");
  } else {
    dire("Kirk", "Le conseil a vote : trouvaille ordinaire (" + pourcent(note) + " %). On la garde quand meme, on ne sait jamais.");
  }

  // Rapport de l'equipe d'exploration
  Serial.println();
  Serial.println("   >> Rapport de l'equipe d'exploration :");
  afficherEnLignes(resume, "      ");
  Serial.println();

  // --- Rangement dans la soute ---
  soute[nombreDansSoute].titre = titre;
  soute[nombreDansSoute].resume = resume;
  soute[nombreDansSoute].adresse = adresse;
  soute[nombreDansSoute].date = dateMaintenant();
  soute[nombreDansSoute].verdict = verdict + " (" + pourcent(note) + " %)";
  nombreDansSoute++;

  if (inquietude > 0.5) dire("Scotty", remplir(AU_HASARD(SCOTTY_PRESQUE_PLEIN)));
  else dire("Scotty", remplir(AU_HASARD(SCOTTY_RANGE)));

  dire("Kirk", "Bien. Tapez go pour repartir, ou dechargement pour vider la soute.");
}



//  Commande "dechargement" 

void decharger() {
  if (nombreDansSoute == 0) {
    dire("Scotty", "La soute est vide, capitaine. Meme pas une miette de biscuit.");
    dire("McCoy", "Normal, c'est Chekov qui a mange les biscuits.");
    return;
  }

  dire("Scotty", "Ouverture de la soute ! " + String(nombreDansSoute) + " trouvaille(s) a decharger.");
  dire("Uhura", "Transmission en texte brut sur le cable USB. Copiez entre les deux lignes.");
  Serial.println();

  // Le texte a copier dans un fichier .txt
  Serial.println("===== DEBUT DU DECHARGEMENT =====");
  Serial.println("Entredeuxprise - soute dechargee le " + dateMaintenant());
  Serial.println("Nombre de trouvailles : " + String(nombreDansSoute));
  Serial.println();
  for (int i = 0; i < nombreDansSoute; i++) {
    Serial.println("Trouvaille " + String(i + 1) + " : " + soute[i].titre);
    Serial.println("Date    : " + soute[i].date);
    Serial.println("Verdict : " + soute[i].verdict);
    Serial.println("Adresse : " + soute[i].adresse);
    Serial.println("Resume  :");
    afficherEnLignes(soute[i].resume, "  ");
    Serial.println();
  }
  Serial.println("===== FIN DU DECHARGEMENT =====");
  Serial.println();

  //  Remise a zero de la soute

  for (int i = 0; i < SOUTE_PLACES; i++) {
    soute[i] = Trouvaille();
  }
  nombreDansSoute = 0;

  dire("Scotty", "Soute videe et balayee, capitaine. Prete pour de nouvelles aventures !");
  dire("Spock", "Je note que nous avons conserve 0 octet inutile. Satisfaisant.");
  dire("McCoy", "\"Satisfaisant\"... C'est sa facon a lui de sauter de joie.");
}



//  Commande "aide"

void aide() {
  Serial.println();
  dire("Uhura", "Voici les commandes a taper dans le moniteur serie :");
  Serial.println("         go            -> exploration d'une page au hasard");
  Serial.println("         dechargement  -> vider la soute en texte (puis remise a zero)");
  Serial.println("         aide          -> ce message");
  dire("Scotty", "Soute actuelle : " + String(nombreDansSoute) + " sur " + String(SOUTE_PLACES) + ".");
}

//  Demarrage de la sonde


void setup() {
  Serial.begin(115200);
  delay(2000);                 
  randomSeed(esp_random());    
  Serial.println();
  Serial.println("============================================================");
  Serial.println("   L'ENTREDEUXPRISE  -  sonde d'exploration");
  Serial.println("   Mission : explorer l'espace lointain... enfin, internet.");
  Serial.println("============================================================");
  Serial.println();

  dire("Kirk", "Journal de bord du capitaine. L'Entredeuxprise est prete au depart.");
  dire("Spock", "Precision : nous sommes une carte ESP32 posee sur un bureau, capitaine.");
  dire("McCoy", "Spock, vous avez le don de gacher les plus beaux discours.");
  dire("Uhura", "Toutes les frequences sont ouvertes, capitaine.");
  dire("Scotty", "La soute est vide et propre. " + String(SOUTE_PLACES) + " places disponibles.");
  dire("Sulu", "Pret a prendre n'importe quel cap. Vraiment n'importe lequel.");
  dire("Chekov", "Tous les systemes sont prets ! Ils ont ete inventes en Russie, d'ailleurs.");
  aide();
  Serial.println();
}



//  Boucle principale : on ecoute le moniteur serie

void loop() {
  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n' || c == '\r') {
      // Une ligne complete a ete tapee
      String commande = ligneTapee;
      ligneTapee = "";
      commande.trim();
      commande.toLowerCase();
      commande.replace("é", "e");     // "déchargement" marche aussi
      commande.replace("É", "e");
      if (commande.length() == 0) continue;

      Serial.println();
      Serial.println("> " + commande);

      if (commande == "go") {
        explorer();
      } else if (commande == "dechargement") {
        decharger();
      } else if (commande == "aide" || commande == "help") {
        aide();
      } else {
        dire("Uhura", "Message incomprehensible, capitaine : \"" + commande + "\".");
        dire("McCoy", "Moi je dis que c'est du klingon. Tapez aide, ca ira plus vite.");
      }
    } else if (ligneTapee.length() < 60) {
      ligneTapee += c;
    }
  }
  delay(10);
}
