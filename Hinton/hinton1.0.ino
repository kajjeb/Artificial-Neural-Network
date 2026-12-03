/*
  HINTON 1 — le cerveau électronique qui joue à pierre-feuille-ciseaux exposition pour kalen en cM2
 
  Bibliothèque à installer : Adafruit NeoPixel.   Carte : "ESP32 Dev Module".
*/
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>


#define PIN_MATRICE_JOUEUR  13
#define PIN_MATRICE_CERVEAU 27
#define PIN_TX_ECRAN        17          
#define PIN_TX_SON          23          
const int BTN[4] = {32, 33, 25, 26};    
const int LED[4] = {18, 19, 21, 22};    
#define TEST_BOUTONS true               
const char* NOM_BTN[4] = {"PIERRE", "FEUILLE", "CISEAUX", "START"};

#define ecoule(depuis, maint) ((int32_t)((maint) - (depuis)) < 0 ? 0u : (uint32_t)((maint) - (depuis)))
#define LED_CARTE    2                  
#define LED_CARTE_ACTIVE false         

//Son df player mini
#define SON_ACTIF    true               
#define SON_VOLUME   20                 
// Les sons de la carte microSD, dossier "mp3" :
#define SON_BONJOUR       1             // 0001.mp3 : la borne s'allume
#define SON_REFLECHIT     2             // 0002.mp3 : Hinton réfléchit
#define SON_TU_GAGNES     3             // 0003.mp3 : tu gagnes la manche
#define SON_HINTON_GAGNE  4             // 0004.mp3 : Hinton gagne la manche
#define SON_NUL           5             // 0005.mp3 : match nul
#define SON_FIN_GAGNE     6             // 0006.mp3 : fin de partie, tu as battu Hinton
#define SON_FIN_PERDU     7             // 0007.mp3 : fin de partie, Hinton a gagné
#define SON_FIN_EGALITE   8             // 0008.mp3 : fin de partie, égalité
#define SON_PRUDENT       9             // 0009.mp3 : tu m'as percé à jour ! (mode prudent)
#define SON_CERVEAU_NEUF 10             // 0010.mp3 : START 5 s, il a tout oublié
#define SON_CLIC         11             // 0011.mp3 : petit clic dans le menu "Qui joue ?"

// Matrices
#define LUM_JOUEUR   5                  
#define LUM_CERVEAU  5
#define J_SERPENTIN  true               
#define J_MIROIR_X   true              
#define J_MIROIR_Y   false              
#define J_ROTATION   90                 
#define C_SERPENTIN  true
#define C_MIROIR_X   true
#define C_MIROIR_Y   false
#define C_ROTATION   90                 

// Le jeu 
#define ROUNDS       20                 
#define THINK_MS     1800               
#define REVEAL_MS    2400               
#define RESET_MS     5000               
#define RALENTI      1                  

// Le cerveau en 3D
#define CERVEAU_3D   1                  
#define TOUR_3D_MS   7000               
#define INCLINE_3D   0.45f              

// La Vie de Pixels

#define VIE_PIXELS   true               
#define YEUX_FIN     true               
#define YEUX_R 255                      
#define YEUX_B 0
#define FIN_ICONE_MS 0                  
#define VIE_GEN_MS   230                

// La démo pour la classe

#define DEMO_APPUI_MS        2000
#define DEMO_COUP_MS         1500        
#define DEMO_MANCHES_TETU    20
#define DEMO_MANCHES_TOURNE  40
#define DEMO_EN_BOUCLE       true        
#define DEMO_PAUSE_FIN_MS    10000       


#define MAX_JOUEURS   12                 
#define CHOIX_MAX_MS  60000              
#define EFFACER_MS    3000

// Le réseau de neurones
#define N_IN   8      
#define N_HID  8      
#define N_OUT  3      
#define LR     1.5f   
// Le rêve 
#define REVE_ACTIF     true             
#define JOURNAL_MAX    200              
#define REVE_MIN       20               
#define REVE_APRES_MS  60000            
#define REVE_PAS_MS    300              
#define REVE_LECONS    200              
#define LR_REVE        0.3f             

// Mode prudent : s'il perd trop
#define FENETRE        10      
#define SEUIL_PRUDENT  3       
#define DUREE_PRUDENT  8       

// Cerveau adaptatif
#define MODE_ADAPTATIF true    
#define ACTIFS_DEPART  6       
#define MIN_ACTIFS     4
#define PERIODE_EVAL   20      
#define SEUIL_SOMMEIL  0.35f   
#define DELAI_REVEIL   40      

Adafruit_NeoPixel matJ(256, PIN_MATRICE_JOUEUR,  NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel matC(256, PIN_MATRICE_CERVEAU, NEO_GRB + NEO_KHZ800);
Preferences prefs;


//  LE CERVEAU 

struct Vue3D { float cy, sy, cp, sp; };              
struct Souvenir { int8_t j, h, res, avant, coup; };

struct Cerveau {
  float    w1[N_HID][N_IN];    // poids : entrées > neurones cachés
  float    b1[N_HID];          // biais des neurones cachés
  float    w2[N_OUT][N_HID];   // poids : neurones cachés > sorties
  float    b2[N_OUT];          // biais des sorties
  uint32_t lecons;             // nombre de leçons reçues
  uint8_t  eveilles;           // bit j = le neurone caché j est éveillé
};
Cerveau cv;

float entree[N_IN];            // ce qu'il sait de la manche d'avant
float cache[N_HID];            // ce que dit chaque neurone caché 
float sortie[N_OUT];           // à quel point il croit à : pierre, feuille, ciseaux

bool  eveille(int j) { return cv.eveilles & (1 << j); }
float sigmoide(float z) { return 1.0f / (1.0f + expf(-z)); }
float auHasard() { return (esp_random() % 2001) / 1000.0f - 1.0f; }      

int demo = 0;                  // 0 = vrai joueur ; 1 = robot têtu ; 2 = robot qui tourne
Cerveau sauvegarde;           

void sauver() { if (!demo) prefs.putBytes("cv", &cv, sizeof(cv)); }   // même débranché, il n'oublie rien


uint8_t masqueDepart() { return MODE_ADAPTATIF ? (uint8_t)((1 << ACTIFS_DEPART) - 1) : 0xFF; }

void cerveauNeuf() {
  for (int j = 0; j < N_HID; j++) {
    for (int i = 0; i < N_IN; i++) cv.w1[j][i] = auHasard();
    cv.b1[j] = 0;
  }
  for (int k = 0; k < N_OUT; k++) {
    for (int j = 0; j < N_HID; j++) cv.w2[k][j] = auHasard();
    cv.b2[k] = 0;
  }
  cv.lecons = 0;
  cv.eveilles = masqueDepart();
  sauver();
}

// PENSER 
void penser() {
  for (int j = 0; j < N_HID; j++) {
    if (!eveille(j)) { cache[j] = 0; continue; }          // un neurone endormi ne dit rien
    float total = cv.b1[j];
    for (int i = 0; i < N_IN; i++) total += cv.w1[j][i] * entree[i];
    cache[j] = sigmoide(total);
  }
  for (int k = 0; k < N_OUT; k++) {
    float total = cv.b2[k];
    for (int j = 0; j < N_HID; j++) total += cv.w2[k][j] * cache[j];
    sortie[k] = sigmoide(total);
  }
}

// APPRENDRE : l'erreur repart en arrière (rétropropagation) et chaque poids est corrigé
bool enReve = false;                   // vrai pendant qu'il rêve
void apprendre(int coupJoueur) {
  float errSortie[N_OUT], errCache[N_HID];
  const float LR_ICI = enReve ? LR_REVE : LR;

  // 1. Chaque sortie compare ce qu'elle a dit avec la bonne réponse (0,9 = oui ; 0,1 = non)
  for (int k = 0; k < N_OUT; k++) {
    float bonneReponse = (k == coupJoueur) ? 0.9f : 0.1f;
    errSortie[k] = (bonneReponse - sortie[k]) * sortie[k] * (1 - sortie[k]);
  }
  // 2. L'erreur remonte vers les neurones cachés, à travers les anciens poids
  for (int j = 0; j < N_HID; j++) {
    float reproche = 0;
    for (int k = 0; k < N_OUT; k++) reproche += errSortie[k] * cv.w2[k][j];
    errCache[j] = eveille(j) ? reproche * cache[j] * (1 - cache[j]) : 0;
  }
  // 3. Correction : vitesse x erreur x ce que le copain avait dit
  for (int k = 0; k < N_OUT; k++) {
    for (int j = 0; j < N_HID; j++) cv.w2[k][j] += LR_ICI * errSortie[k] * cache[j];
    cv.b2[k] += LR_ICI * errSortie[k];
  }
  for (int j = 0; j < N_HID; j++) {
    for (int i = 0; i < N_IN; i++) cv.w1[j][i] += LR_ICI * errCache[j] * entree[i];
    cv.b1[j] += LR_ICI * errCache[j];
  }
  if (enReve) return;                      // le rêve sauvegarde lui-même, de temps en temps
  cv.lecons++;
  sauver();
}


//  LA PARTIE

enum Etat { ACCUEIL, REFLECHIT, VERROUILLE, REVELE, FIN, CHOIX, SAISIE };
Etat etat = ACCUEIL;
uint32_t tEtat = 0;

int manche = 0, vHinton = 0, vJoueur = 0, nuls = 0;
int dernierJ = -1, avantDernierJ = -1, dernierH = -1, dernierRes = 0;   // J = joueur, H = Hinton
int coupHinton = -1, coupJoueur = -1, resHinton = 0, prediction = -1;
uint32_t totManches = 0, totHinton = 0;

int etoile = -1;                     // le neurone caché qui a le plus voté
int pAvant = -1, pApres = -1;        // à quel point il croyait à ton vrai coup

int8_t fenetre[FENETRE];             // derniers résultats (mode prudent)
int    fenN = 0, fenPos = 0;
bool   prudent = false;
int    prudentRestant = 0;

int8_t histo[10];                    // 10 dernières manches, pour la matrice du cerveau
int    histoN = 0;

int    evalN = 0, evalV = 0, depuisChangement = 0;
float  tauxPrecedent = -1;
char   evenement[24] = "";
uint32_t evenementJusqua = 0;
int    animNeurone = -1;             // neurone qui se réveille ou s'endort
bool   animReveil = false;
uint32_t animDebut = 0;

uint8_t ledMode[4] = {0, 0, 0, 2};   // LEDs des boutons : 0 éteint, 1 allumé, 2 clignote
bool    ecranAJour = false;

// La Vie de Pixels (voir plus bas)
uint8_t  vieAge[256];                  // 0 = vide
int      vieGen = 0;
uint32_t vieDerniere = 0;
bool     vieEnCours = false;

void leds(int p, int f, int c, int s) { ledMode[0] = p; ledMode[1] = f; ledMode[2] = c; ledMode[3] = s; }

int nbEveilles() {
  int n = 0;
  for (int j = 0; j < N_HID; j++) if (eveille(j)) n++;
  return n;
}

void annoncer(const char *txt) {
  snprintf(evenement, sizeof(evenement), "%s", txt);
  evenementJusqua = millis() + 6000;
  Serial.println(txt);
}

// ---- Le son : on envoie au DFPlayer des messages
void sonCommande(uint8_t cmd, uint16_t param) {
  uint8_t m[10] = {0x7E, 0xFF, 0x06, cmd, 0x00, (uint8_t)(param >> 8), (uint8_t)param, 0, 0, 0xEF};
  uint16_t somme = 0;
  for (int i = 1; i < 7; i++) somme += m[i];
  somme = -somme;
  m[7] = somme >> 8;
  m[8] = somme & 0xFF;
  Serial1.write(m, 10);
}

void jouerSon(int n) {                 // joue mp3/000n.mp3 ; un nouveau son coupe le précédent
  if (SON_ACTIF) sonCommande(0x12, n);
}

// Ce que Hinton sait avant de jouer : la manche précédente
void entreesDe(int j, int h, int res, int avant) {
  for (int i = 0; i < N_IN; i++) entree[i] = 0;
  if (j >= 0) entree[j] = 1;                               // ton dernier coup
  if (h >= 0) entree[3 + h] = 1;                           // son dernier coup
  entree[6] = res;                                         // +1 tu avais gagné, -1 perdu, 0 égalité
  entree[7] = (avant < 0) ? 0 : (j == avant ? 1 : -1);     // as-tu rejoué pareil ?
}
void construireEntrees() { entreesDe(dernierJ, dernierH, dernierRes, avantDernierJ); }

void debutManche() {
  jouerSon(SON_REFLECHIT);
  construireEntrees();
  penser();

  // Le coup que tu vas le plus probablement jouer (tirage au sort entre les quasi ex-aequo)
  int meilleur = 0;
  for (int k = 1; k < N_OUT; k++) if (sortie[k] > sortie[meilleur]) meilleur = k;
  int candidats[N_OUT], n = 0;
  for (int k = 0; k < N_OUT; k++) if (sortie[k] >= sortie[meilleur] - 0.02f) candidats[n++] = k;
  prediction = candidats[esp_random() % n];

  // Le neurone qui a poussé le plus fort vers la prédiction (il clignotera en jaune)
  etoile = -1;
  float meilleurVote = -1e9;
  for (int j = 0; j < N_HID; j++) {
    if (!eveille(j)) continue;
    float vote = cv.w2[prediction][j] * cache[j];
    if (vote > meilleurVote) { meilleurVote = vote; etoile = j; }
  }
  pAvant = pApres = -1;

  if (prudent) coupHinton = esp_random() % 3;              // vrai hasard : impossible à deviner
  else         coupHinton = (prediction + 1) % 3;          // le coup qui bat ta prédiction

  coupJoueur = -1;
  etat = REFLECHIT;
  tEtat = millis();
  leds(0, 0, 0, 0);
  ecranAJour = false;
}

// Les sorties en pourcentages
int pourcent(const float s[N_OUT], int k) {
  float somme = 0;
  for (int i = 0; i < N_OUT; i++) somme += s[i];
  return somme > 0 ? (int)(100 * s[k] / somme + 0.5f) : 33;
}

// Après la leçon 
void mesurerLecon(int coup) {
  float c[N_HID], s[N_OUT];
  memcpy(c, cache, sizeof(c));
  memcpy(s, sortie, sizeof(s));
  penser();                                              // on refait le calcul avec le cerveau corrigé
  pApres = pourcent(sortie, coup);
  memcpy(cache, c, sizeof(c));                           // et on remet ce qu'il pensait avant, pour l'affichage
  memcpy(sortie, s, sizeof(s));
}

void demarrerPartie() {
  manche = vHinton = vJoueur = nuls = 0;
  dernierJ = avantDernierJ = dernierH = -1;
  dernierRes = 0;
  prudent = false;
  prudentRestant = 0;
  fenN = fenPos = 0;
  debutManche();
}

void quitterDemo() {
  if (!demo) return;
  cv = sauvegarde;                     // il retrouve son vrai cerveau, intact
  demo = 0;
  histoN = 0;
}

void nouvellePartie() {
  quitterDemo();
  demarrerPartie();
}

void lancerDemo(int robot) {
  quitterDemo();
  sauvegarde = cv;
  demo = robot;                        // à partir d'ici, plus rien n'est écrit en mémoire flash
  cerveauNeuf();                       // un cerveau tout neuf : la classe le voit apprendre depuis zéro
  histoN = 0;
  annoncer(robot == 1 ? "DEMO : ROBOT TETU" : "DEMO : ROBOT TOURNE");
  demarrerPartie();
}

int nbManches() { return demo == 1 ? DEMO_MANCHES_TETU : demo == 2 ? DEMO_MANCHES_TOURNE : ROUNDS; }

int coupRobot() {
  if (demo == 1) return 0;                               // le robot  : toujours PIERRE
  return dernierJ < 0 ? 0 : (dernierJ + 1) % 3;          // le robot qui tourne : pierre, feuille, ciseaux...
}

void verrouiller() {                   // son coup est choisi : à toi de jouer
  etat = VERROUILLE;
  tEtat = millis();
  leds(2, 2, 2, 0);
  ecranAJour = false;
}

// Mode prudent : surveille les dernières manches
void majPrudence(int res) {
  if (prudent) {
    if (--prudentRestant <= 0) {
      prudent = false;
      fenN = fenPos = 0;
      Serial.println("Hinton redevient malin");
    }
    return;
  }
  fenetre[fenPos] = res;
  fenPos = (fenPos + 1) % FENETRE;
  if (fenN < FENETRE) fenN++;
  int gagne = 0, perdu = 0;
  for (int i = 0; i < fenN; i++) {
    if (fenetre[i] > 0) gagne++;
    else if (fenetre[i] < 0) perdu++;
  }
  if (fenN >= 6 && perdu - gagne >= SEUIL_PRUDENT) {
    prudent = true;
    prudentRestant = DUREE_PRUDENT;
    Serial.println("On a percé Hinton : mode prudent");
  }
}

// Cerveau adaptatif : bilan toutes les PERIODE_EVAL manches
void evalAdaptatif(int res) {
  if (!MODE_ADAPTATIF) return;
  depuisChangement++;
  evalN++;
  if (res > 0) evalV++;
  if (evalN < PERIODE_EVAL) return;

  float taux = (float)evalV / evalN;
  evalN = evalV = 0;
  int faible = -1;
  float forceFaible = 1e9;
  for (int j = 0; j < N_HID; j++) {
    if (!eveille(j)) continue;
    float force = 0;                                       // les sorties écoutent-elles ce neurone ?
    for (int k = 0; k < N_OUT; k++) force += fabsf(cv.w2[k][j]);
    if (force < forceFaible) { forceFaible = force; faible = j; }
  }
  char txt[24];
  if (faible >= 0 && forceFaible < SEUIL_SOMMEIL && nbEveilles() > MIN_ACTIFS) {
    cv.eveilles &= ~(1 << faible);                         // plus personne ne l'écoute : il s'endort
    snprintf(txt, sizeof(txt), "N%d S'ENDORT", faible + 1);
    animNeurone = faible; animReveil = false; animDebut = millis();
    depuisChangement = 0;
    annoncer(txt);
    sauver();
  } else if (tauxPrecedent >= 0 && taux <= tauxPrecedent + 0.02f && nbEveilles() < N_HID
             && depuisChangement >= DELAI_REVEIL) {
    for (int j = 0; j < N_HID; j++) {
      if (eveille(j)) continue;
      cv.eveilles |= (1 << j);                             // pas de progrès : il réveille une réserve,
      for (int i = 0; i < N_IN; i++) cv.w1[j][i] = auHasard();   // qui repart avec des poids neufs
      cv.b1[j] = 0;
      snprintf(txt, sizeof(txt), "N%d SE REVEILLE !", j + 1);
      animNeurone = j; animReveil = true; animDebut = millis();
      depuisChangement = 0;
      annoncer(txt);
      sauver();
      break;
    }
  }
  tauxPrecedent = taux;
}

// Les yeux 
#define HUMEUR_REPOS   0
#define HUMEUR_CONTENT 1                // heureux
#define HUMEUR_TRISTE  2                // il regarde par terre
#define HUMEUR_FACHE   3                // colère 
#define HUMEUR_ETONNE  4                // surpris
#define HUMEUR_DORT    5                // il rêve
#define HUMEUR_PANIQUE 6                // un oeil grand, l'autre petit
#define HUMEUR_ENNUI   9                // paupières à moitié fermées
#define HUMEUR_MEFIANT 10               // il plisse les yeux et te surveille ( Sonar ?)
#define ENNUI_MS       30000            // 30 s sans bouton 

// Quelle humeur montrer ? (de SON point de vue)
int      humeurBase = HUMEUR_REPOS, humeurDebut = HUMEUR_REPOS;   // à la fin d'une partie : d'abord humeurDebut, puis humeurBase
uint32_t tHumeur = 0, surpriseJusqua = 0;
bool     unePartieJouee = false;        // après la 1re vraie partie, les yeux restent (même à l'accueil)

void humeurApresPartie() {
  int ecart = vJoueur - vHinton;                                // > 0 : il a perdu la partie
  humeurDebut = HUMEUR_REPOS;
  if (ecart >= 6)      { humeurDebut = HUMEUR_PANIQUE; humeurBase = HUMEUR_TRISTE; }   // grosse défaite : panique, puis triste
  else if (ecart >= 3) { humeurDebut = HUMEUR_FACHE;   humeurBase = HUMEUR_TRISTE; }   // il perd souvent : colère, puis triste
  else if (ecart > 0)  humeurBase = HUMEUR_TRISTE;
  else if (ecart < 0)  humeurBase = HUMEUR_CONTENT;                                    // il gagne : heureux (clin d'oeil)
  else                 humeurBase = HUMEUR_MEFIANT;                                    // égalité : il te surveille
  tHumeur = millis();
  if (!demo) unePartieJouee = true;
}

// Le journal des vraies manches (pour rêver) : un anneau de 200 souvenirs
Souvenir journal[JOURNAL_MAX];
int  journalN = 0, journalPos = 0;
bool reveAFaire = true;                // un rêve est permis (au démarrage, puis après chaque nouvelle partie)
bool reveActif = false;
int  reveFaites = 0, reveDepuisSauve = 0;
uint32_t reveProchain = 0, tDernierBouton = 0, totReves = 0;

void journalNoter(int coup) {
  Souvenir &s = journal[journalPos];
  s.j = dernierJ; s.h = dernierH; s.res = dernierRes; s.avant = avantDernierJ; s.coup = coup;
  journalPos = (journalPos + 1) % JOURNAL_MAX;
  if (journalN < JOURNAL_MAX) journalN++;
  reveAFaire = true;
}
void journalSauver() {                 // une seule écriture, à la fin de chaque vraie partie
  prefs.putBytes("jr", journal, sizeof(journal));
  prefs.putUInt("jn", journalN);
  prefs.putUInt("jp", journalPos);
}

void joueurJoue(int coup) {
  coupJoueur = coup;
  if (coup == coupHinton)                 resHinton = 0;
  else if (coupHinton == (coup + 1) % 3)  resHinton = 1;   // Hinton gagne
  else                                    resHinton = -1;

  manche++;
  if (resHinton > 0) vHinton++; else if (resHinton < 0) vJoueur++; else nuls++;
  if (!demo) {                             // les manches de démo ne comptent pas dans le total
    totManches++;
    if (resHinton > 0) totHinton++;
    prefs.putUInt("tm", totManches);
    prefs.putUInt("th", totHinton);
  }

  if (histoN < 10) histo[histoN++] = resHinton;
  else { for (int i = 0; i < 9; i++) histo[i] = histo[i + 1]; histo[9] = resHinton; }

  bool etaitPrudent = prudent;
  majPrudence(resHinton);
  if (prudent && !etaitPrudent) jouerSon(SON_PRUDENT);      // il vient de se faire percer à jour
  else jouerSon(resHinton > 0 ? SON_HINTON_GAGNE : resHinton < 0 ? SON_TU_GAGNES : SON_NUL);
  pAvant = pourcent(sortie, coup);
  if (!demo) journalNoter(coup);           // un souvenir de plus pour ses rêves
  apprendre(coup);                         // la leçon : voilà ce que tu as vraiment joué
  mesurerLecon(coup);
  if (!demo) evalAdaptatif(resHinton);

  avantDernierJ = dernierJ;
  dernierJ = coup;
  dernierH = coupHinton;
  dernierRes = -resHinton;

  leds(coup == 0, coup == 1, coup == 2, 0);
  etat = REVELE;
  tEtat = millis();
  ecranAJour = false;
}

//  LES JOUEURS ET LA TABLE DES SCORES

struct Joueur {
  char     nom[4];                     // 3 lettres + fin de texte
  uint16_t parties, manches, victoires, defaites;   // victoires et défaites DU JOUEUR contre Hinton
  uint8_t  record;                     // le plus de manches gagnées en une partie
};
Joueur joueurs[MAX_JOUEURS];
int    nbJoueurs = 0;
int    joueurActif = -1;               // -1 = invité (pas noté)
int    curseur = 0;                    // dans la liste "Qui joue ?"
char   nomSaisie[4] = "AAA";
int    posSaisie = 0;

void sauverJoueurs() {
  prefs.putBytes("joueurs", joueurs, sizeof(joueurs));
  prefs.putUInt("nbj", nbJoueurs);
}

// La liste "Qui joue ?" : 
bool nouveauPossible() { return nbJoueurs < MAX_JOUEURS; }
int  nbChoix()         { return nbJoueurs + (nouveauPossible() ? 1 : 0) + 1; }
int  choixNouveau()    { return nouveauPossible() ? nbJoueurs : -1; }
int  choixInvite()     { return nbChoix() - 1; }

void ouvrirChoix() {
  quitterDemo();
  etat = CHOIX;
  tEtat = millis();
  if (joueurActif >= 0 && joueurActif < nbJoueurs) curseur = joueurActif;    // le dernier joueur d'abord
  else curseur = nouveauPossible() ? choixNouveau() : choixInvite();
  leds(2, 2, 1, 1);
  ecranAJour = false;
}

void validerChoix() {
  if (curseur == choixNouveau()) {
    strcpy(nomSaisie, "AAA");
    posSaisie = 0;
    etat = SAISIE;
    tEtat = millis();
    leds(2, 2, 1, 1);
    ecranAJour = false;
    return;
  }
  joueurActif = (curseur < nbJoueurs) ? curseur : -1;
  prefs.putUInt("dernier", joueurActif < 0 ? 255 : joueurActif);
  nouvellePartie();
}

void validerNom() {
  joueurActif = -1;
  for (int k = 0; k < nbJoueurs; k++)                  // ce nom existe déjà : c'est lui
    if (strcmp(joueurs[k].nom, nomSaisie) == 0) joueurActif = k;
  if (joueurActif < 0 && nouveauPossible()) {
    Joueur &j = joueurs[nbJoueurs];
    memset(&j, 0, sizeof(j));
    strcpy(j.nom, nomSaisie);
    joueurActif = nbJoueurs++;
    sauverJoueurs();
    char txt[24];
    snprintf(txt, sizeof(txt), "BIENVENUE %s !", nomSaisie);
    annoncer(txt);
  }
  prefs.putUInt("dernier", joueurActif < 0 ? 255 : joueurActif);
  nouvellePartie();
}

void changerLettre(int sens) {
  char &c = nomSaisie[posSaisie];
  c = 'A' + (c - 'A' + sens + 26) % 26;
  tEtat = millis();
  ecranAJour = false;
}

void lettreSuivante() {
  if (++posSaisie >= 3) validerNom();
  else { tEtat = millis(); ecranAJour = false; }
}

void effacerJoueur(int k) {
  if (k < 0 || k >= nbJoueurs) return;
  char txt[24];
  snprintf(txt, sizeof(txt), "%s EFFACE", joueurs[k].nom);
  for (int i = k; i < nbJoueurs - 1; i++) joueurs[i] = joueurs[i + 1];
  nbJoueurs--;
  memset(&joueurs[nbJoueurs], 0, sizeof(Joueur));
  if (joueurActif == k) joueurActif = -1;
  else if (joueurActif > k) joueurActif--;
  if (curseur >= nbChoix()) curseur = nbChoix() - 1;
  sauverJoueurs();
  annoncer(txt);
  tEtat = millis();
  ecranAJour = false;
}

void noterPartie() {                   // à la fin d'une vraie partie : la ligne du joueur dans la table
  if (demo || joueurActif < 0) return;
  Joueur &j = joueurs[joueurActif];
  j.parties++;
  j.manches   += manche;
  j.victoires += vJoueur;
  j.defaites  += vHinton;
  if (vJoueur > j.record) {
    bool premier = (j.parties > 1);
    j.record = vJoueur;
    if (premier) annoncer("NOUVEAU RECORD !");
  }
  sauverJoueurs();
}

void finPartie() {
  jouerSon(vJoueur > vHinton ? SON_FIN_GAGNE : vHinton > vJoueur ? SON_FIN_PERDU : SON_FIN_EGALITE);
  noterPartie();
  if (!demo) journalSauver();
  humeurApresPartie();
  etat = FIN;
  tEtat = millis();
  vieEnCours = false;                    // la Vie de Pixels repart d'une nouvelle graine
  leds(0, 0, 0, 2);
  ecranAJour = false;
}

void toutOublier() {                       // START maintenu 5 secondes
  quitterDemo();
  cerveauNeuf();
  totManches = totHinton = 0;
  prefs.putUInt("tm", 0);
  prefs.putUInt("th", 0);
  histoN = 0;
  evalN = evalV = depuisChangement = 0;
  tauxPrecedent = -1;
  journalN = journalPos = 0;               // un cerveau neuf n'a plus de souvenirs à rêver
  journalSauver();
  etat = ACCUEIL;
  leds(0, 0, 0, 2);
  jouerSon(SON_CERVEAU_NEUF);
  annoncer("CERVEAU NEUF");
  ecranAJour = false;
}


// experience replay

float reveEntree[N_IN], reveCache[N_HID], reveSortie[N_OUT];   // ce qu'il pensait avant de s'endormir
int   reveCoup = -1;                                            // le coup du souvenir en cours

void reveCommencer() {
  memcpy(reveEntree, entree, sizeof(entree));
  memcpy(reveCache, cache, sizeof(cache));
  memcpy(reveSortie, sortie, sizeof(sortie));
  reveActif = true; enReve = true;
  reveFaites = 0; reveDepuisSauve = 0; reveCoup = -1;
  reveProchain = millis() + 1500;
  annoncer("HINTON REVE...");
}

void reveFinir(bool reveille) {
  enReve = false; reveActif = false;
  if (reveDepuisSauve > 0) sauver();                  // ce qu'il a appris en rêve, gardé en mémoire
  totReves += reveFaites;
  prefs.putUInt("rv", totReves);
  memcpy(entree, reveEntree, sizeof(entree));         // l'affichage retrouve la dernière vraie manche
  memcpy(cache, reveCache, sizeof(cache));
  memcpy(sortie, reveSortie, sizeof(sortie));
  if (!reveille) reveAFaire = false;                  // rêve complet : il se repose jusqu'à la prochaine partie
  char txt[24];
  snprintf(txt, sizeof(txt), "%d SOUVENIRS REVES", reveFaites);
  if (reveFaites > 0) annoncer(reveille ? "REVEILLE !" : txt);
  ecranAJour = false;
}

void reveEtape() {                                    // un souvenir au hasard, rejoué et appris doucement
  const Souvenir &s = journal[esp_random() % journalN];
  entreesDe(s.j, s.h, s.res, s.avant);
  penser();
  reveCoup = s.coup;
  apprendre(s.coup);
  reveFaites++;
  if (++reveDepuisSauve >= 50) { sauver(); reveDepuisSauve = 0; }   // pas trop d'écritures en mémoire flash
}




//  Pixel art 16x16

const char *ICON_PIERRE[16] = {
  "................",
  "................",
  ".....######.....",
  "...##########...",
  "..############..",
  "..###oo#######..",
  ".####oo########.",
  ".##############.",
  ".#########oo###.",
  ".#########oo###.",
  ".##############.",
  "..####oo######..",
  "...###oo#####...",
  ".....######.....",
  "................",
  "................"};

const char *ICON_FEUILLE[16] = {
  "................",
  "...#######......",
  "...########.....",
  "...#########....",
  "...##########...",
  "...##########...",
  "...#oooooooo#...",
  "...##########...",
  "...#oooooooo#...",
  "...##########...",
  "...#oooooooo#...",
  "...##########...",
  "...#oooooooo#...",
  "...##########...",
  "...##########...",
  "................"};

const char *ICON_CISEAUX[16] = {
  "................",
  ".##..........##.",
  "..##........##..",
  "...##......##...",
  "....##....##....",
  ".....##..##.....",
  "......####......",
  ".......##.......",
  "......####......",
  ".....##..##.....",
  "..ooo#....#ooo..",
  ".o...o....o...o.",
  ".o...o....o...o.",
  ".o...o....o...o.",
  "..ooo......ooo..",
  "................"};

const char *ICON_CADENAS[16] = {
  "................",
  "................",
  "......####......",
  ".....#....#.....",
  "....#......#....",
  "....#......#....",
  "....#......#....",
  "...##########...",
  "...##########...",
  "...####..####...",
  "...####..####...",
  "...##########...",
  "...##########...",
  "...##########...",
  "................",
  "................"};

const char *ICON_H[16] = {
  "................",
  "................",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "..############..",
  "..############..",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "..###......###..",
  "................",
  "................"};

const char *ICON_TROPHEE[16] = {
  "................",
  "..############..",
  "..############..",
  "###.########.###",
  "#.#.########.#.#",
  "#.#.########.#.#",
  ".##.########.##.",
  "....########....",
  ".....######.....",
  "......####......",
  ".......##.......",
  ".......##.......",
  ".....######.....",
  "....########....",
  "....########....",
  "................"};

const char *ICON_EGAL[16] = {
  "................",
  "................",
  "................",
  "................",
  "................",
  "..############..",
  "..############..",
  "................",
  "................",
  "..############..",
  "..############..",
  "................",
  "................",
  "................",
  "................",
  "................"};

// Police 5x7 pour faire défiler HINTON (5 bits par ligne)
const uint8_t F_H[7] = {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001};
const uint8_t F_I[7] = {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110};
const uint8_t F_N[7] = {0b10001, 0b11001, 0b10101, 0b10101, 0b10011, 0b10001, 0b10001};
const uint8_t F_T[7] = {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100};
const uint8_t F_O[7] = {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110};
const uint8_t *TEXTE[6] = {F_H, F_I, F_N, F_T, F_O, F_N};
const int TEXTE_LARGEUR = 16 + 6 * 6;   // 16 colonnes vides puis 6 lettres de 6 colonnes

// Petite police 3x5 pour écrire les noms sur la matrice (A à Z, puis + et ?)
const uint8_t F35[28][5] = {
  {2,5,7,5,5}, {6,5,6,5,6}, {3,4,4,4,3}, {6,5,5,5,6}, {7,4,6,4,7}, {7,4,6,4,4}, {3,4,5,5,3},
  {5,5,7,5,5}, {7,2,2,2,7}, {1,1,1,5,2}, {5,5,6,5,5}, {4,4,4,4,7}, {5,7,7,5,5}, {6,5,5,5,5},
  {2,5,5,5,2}, {6,5,6,4,4}, {2,5,5,6,3}, {6,5,6,5,5}, {3,4,2,1,6}, {7,2,2,2,2}, {5,5,5,5,7},
  {5,5,5,5,2}, {5,5,7,7,5}, {5,5,2,5,5}, {5,5,2,2,2}, {7,1,2,4,7}, {0,2,7,2,0}, {6,1,2,0,2}};


//  LE CERVEAU EN 3D

struct Ovale { float cx, cy, cz, rx, ry, rz; };
const Ovale OVALES[4] = {
  {-0.24f,  0.12f,  0.05f, 0.46f, 0.55f, 0.92f},   // hémisphère gauche
  { 0.24f,  0.12f,  0.05f, 0.46f, 0.55f, 0.92f},   // hémisphère droit
  { 0.00f, -0.38f, -0.58f, 0.46f, 0.24f, 0.30f},   // cervelet (derrière, en bas)
  { 0.00f, -0.62f, -0.22f, 0.13f, 0.38f, 0.13f}};  // tronc cérébral
const float ETINCELLES[6][3] = {                     // neurones qui s'allument, posés sur la surface
  {-0.45f, 0.45f, 0.35f}, {0.50f, 0.30f, -0.30f}, {-0.30f, 0.55f, -0.55f},
  {0.35f, 0.60f, 0.40f}, {-0.62f, 0.05f, -0.10f}, {0.62f, 0.00f, 0.55f}};


// Caméra -> repère du cerveau : on défait l'inclinaison, puis le tour
void versCerveau(const Vue3D &v, float x, float y, float z, float &X, float &Y, float &Z) {
  float y1 = v.cp * y + v.sp * z, z1 = -v.sp * y + v.cp * z;
  X = v.cy * x - v.sy * z1;
  Y = y1;
  Z = v.sy * x + v.cy * z1;
}

// Un rayon : renvoie la couleur (r, g, b entre 0 et 1), ou false s'il passe à côté
bool rayon3D(const Vue3D &v, float sx, float sy, float lx, float ly, float lz, uint32_t t,
             float &r, float &g, float &b) {
  float ox, oy, oz, dx, dy, dz;
  versCerveau(v, sx, sy, 3.0f, ox, oy, oz);
  versCerveau(v, 0, 0, -1.0f, dx, dy, dz);
  float tMin = 1e9f; int quel = -1;
  for (int k = 0; k < 4; k++) {
    const Ovale &e = OVALES[k];
    float px = (ox - e.cx) / e.rx, py = (oy - e.cy) / e.ry, pz = (oz - e.cz) / e.rz;
    float qx = dx / e.rx, qy = dy / e.ry, qz = dz / e.rz;
    float a = qx * qx + qy * qy + qz * qz, bb = px * qx + py * qy + pz * qz;
    float c = px * px + py * py + pz * pz - 1;
    float delta = bb * bb - a * c;
    if (delta < 0) continue;
    float tt = (-bb - sqrtf(delta)) / a;
    if (tt > 0 && tt < tMin) { tMin = tt; quel = k; }
  }
  if (quel < 0) return false;
  const Ovale &e = OVALES[quel];
  float X = ox + tMin * dx, Y = oy + tMin * dy, Z = oz + tMin * dz;
  float nx = (X - e.cx) / (e.rx * e.rx), ny = (Y - e.cy) / (e.ry * e.ry), nz = (Z - e.cz) / (e.rz * e.rz);
  float nl = sqrtf(nx * nx + ny * ny + nz * nz);
  nx /= nl; ny /= nl; nz /= nl;

  // Les plis (circonvolutions) : des vagues tordues qui suivent la surface
  float pli;
  if (quel < 2) {
    float vague = sinf(10.5f * Z + 3.2f * sinf(5.0f * Y + 1.3f) + 2.4f * sinf(6.0f * X))
                + 0.8f * sinf(9.0f * Y - 2.6f * sinf(6.5f * Z));
    pli = fminf(1.0f, fabsf(vague) * 1.6f);          // 0 au fond d'un sillon, 1 sur une bosse
    pli *= fminf(1.0f, fabsf(X) * 9.0f);             // le grand sillon entre les deux hémisphères
  } else if (quel == 2) {
    pli = fminf(1.0f, fabsf(sinf(34.0f * Y)) * 1.8f); // le cervelet a de fines lamelles
  } else {
    pli = 1.0f;
  }

  float lum = nx * lx + ny * ly + nz * lz;
  if (lum < 0) lum = 0;
  lum = 0.22f + 0.78f * lum;
  float f = lum * (0.22f + 0.78f * pli);
  if (quel == 3) f *= 0.6f;

  // Rose sur les bosses, violet au fond des sillons
  r = f * (0.55f + 0.45f * pli);
  g = f * 0.20f * pli;
  b = f * (0.75f - 0.25f * pli);

  // Étincelles : des neurones s'allument chacun à leur tour, en bleu-blanc
  if (quel < 2) {
    for (int k = 0; k < 6; k++) {
      uint32_t ph = (t + k * 977) % 2600;            // chacune a son rythme
      if (ph > 700) continue;
      float force = sinf(ph * PI / 700.0f);
      float ex = ETINCELLES[k][0] - X, ey = ETINCELLES[k][1] - Y, ez = ETINCELLES[k][2] - Z;
      float d2 = ex * ex + ey * ey + ez * ez;
      if (d2 > 0.08f) continue;
      float s = force * (1.0f - d2 / 0.08f);
      r += s * 0.7f; g += s * 0.9f; b += s * 1.0f;
    }
  }
  return true;
}

void dessiner3D(Adafruit_NeoPixel &m, int (*xy)(int, int)) {
  uint32_t t = millis();
  float angle = (t % TOUR_3D_MS) * 2 * PI / TOUR_3D_MS;
  float balance = INCLINE_3D + 0.12f * sinf(t * 2 * PI / (TOUR_3D_MS * 1.7f));  // il hoche un peu la tête
  Vue3D v = {cosf(angle), sinf(angle), cosf(balance), sinf(balance)};
  float lx, ly, lz;                                  // la lampe : en haut à gauche, devant, fixe
  versCerveau(v, -0.45f, 0.60f, 0.66f, lx, ly, lz);
  const float ECHELLE = 1.18f / 8.0f;                // les 16 LEDs couvrent de -1,18 à +1,18
  const float SOUS[4][2] = {{-0.25f, -0.25f}, {0.25f, -0.25f}, {-0.25f, 0.25f}, {0.25f, 0.25f}};
  m.clear();
  for (int py = 0; py < 16; py++)
    for (int px = 0; px < 16; px++) {
      float R = 0, G = 0, B = 0;
      for (int s = 0; s < 4; s++) {                  // 4 rayons par LED : des bords plus doux
        float r, g, b;
        float sx = (px + 0.5f + SOUS[s][0] - 8) * ECHELLE;
        float sy = (8 - py - 0.5f - SOUS[s][1]) * ECHELLE + 0.06f;
        if (rayon3D(v, sx, sy, lx, ly, lz, t, r, g, b)) { R += r; G += g; B += b; }
      }
      int ir = (int)(R * 64), ig = (int)(G * 64), ib = (int)(B * 64);   // 4 rayons x 64 = 256
      if (ir | ig | ib)
        m.setPixelColor(xy(px, py), m.Color(min(ir, 255), min(ig, 255), min(ib, 255)));
    }
  m.show();
}


//  LA VIE DE PIXELS
#define YEUX_R 255
#define YEUX_G 180   // par exemple : 255, 180, 0 donne un jaune/doré ; mets 0 pour du rouge pur
#define YEUX_B 0

void vieSemer() {                      // une nouvelle poignée de cellules au hasard (environ 32 %)
  for (int i = 0; i < 256; i++) vieAge[i] = (esp_random() % 100) < 32 ? 1 : 0;
  vieGen = 0;
}

void vieGeneration() {
  uint8_t neuf[256];
  int pop = 0;
  for (int y = 0; y < 16; y++)
    for (int x = 0; x < 16; x++) {
      int n = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
          if ((dx || dy) && vieAge[((y + dy + 16) % 16) * 16 + (x + dx + 16) % 16]) n++;
      int i = y * 16 + x;
      bool vit = (n == 3) || (n == 2 && vieAge[i]);
      neuf[i] = vit ? (vieAge[i] < 250 ? vieAge[i] + 1 : 250) : 0;
      if (vit) pop++;
    }
  memcpy(vieAge, neuf, sizeof(vieAge));
  vieGen++;
  if (pop < 10 || vieGen > 70) vieSemer();   // presque tout est mort, ou ça tourne en rond : on ressème
}

void dessinerVie(Adafruit_NeoPixel &m, int (*xy)(int, int)) {
  uint32_t maintenant = millis();
  if (!vieEnCours) { vieSemer(); vieEnCours = true; vieDerniere = maintenant; }
  if (maintenant - vieDerniere >= VIE_GEN_MS) { vieDerniere = maintenant; vieGeneration(); }
  for (int i = 0; i < 256; i++) {
    uint8_t a = vieAge[i];
    if (!a) continue;
    uint32_t c = a <= 1 ? m.Color(230, 230, 230)      // vient de naître : blanc
               : a < 4  ? m.Color(27, 169, 184)       // jeune : cyan
               : a < 10 ? m.Color(40, 88, 204)        // adulte : bleu
               :          m.Color(140, 56, 204);      // ancienne : violet
    m.setPixelColor(xy(i % 16, i / 16), c);
  }
}

//  LA MATRICE DU JOUEUR

int xyJ(int x, int y) {
  int t;
  if (J_ROTATION == 90)       { t = x; x = 15 - y; y = t; }
  else if (J_ROTATION == 180) { x = 15 - x; y = 15 - y; }
  else if (J_ROTATION == 270) { t = x; x = y; y = 15 - t; }
  if (J_MIROIR_X) x = 15 - x;
  if (J_MIROIR_Y) y = 15 - y;
  if (J_SERPENTIN && (y & 1)) return y * 16 + (15 - x);
  return y * 16 + x;
}

void icone(const char *const bmp[16], uint32_t a, uint32_t b) {
  for (int y = 0; y < 16; y++)
    for (int x = 0; x < 16; x++) {
      char c = bmp[y][x];
      if (c == '#') matJ.setPixelColor(xyJ(x, y), a);
      else if (c == 'o') matJ.setPixelColor(xyJ(x, y), b);
    }
}

void cadre(uint32_t c) {
  for (int i = 0; i < 16; i++) {
    matJ.setPixelColor(xyJ(i, 0), c);
    matJ.setPixelColor(xyJ(i, 15), c);
    matJ.setPixelColor(xyJ(0, i), c);
    matJ.setPixelColor(xyJ(15, i), c);
  }
}

void lettre35(char c, int x0, int y0, uint32_t col) {
  int k = (c >= 'A' && c <= 'Z') ? c - 'A' : c == '+' ? 26 : 27;
  for (int r = 0; r < 5; r++)
    for (int b = 0; b < 3; b++)
      if ((F35[k][r] >> (2 - b)) & 1) matJ.setPixelColor(xyJ(x0 + b, y0 + r), col);
}

void nom35(const char *nom, uint32_t col) {
  for (int i = 0; i < 3 && nom[i]; i++) lettre35(nom[i], 1 + i * 5, 5, col);
}


//  LES YEUX DE HINTON


int      yeuxDX = 0, yeuxDY = 0;        // où il regarde maintenant (en pixels)
int      yeuxCibleX = 0, yeuxCibleY = 0;
uint32_t yeuxProchainRegard = 0, yeuxProchainPas = 0;
uint32_t yeuxDebutClin = 0, yeuxProchainClin = 0;
bool     yeuxDouble = false;            // parfois deux clignements de suite
int      yeuxJX = 0;                    // tremblement
uint32_t yeuxProchainTremble = 0;

// 0 = ouvert, 1 = fermé : un clignement dure 180 ms (900 ms quand il s'ennuie : il soupire)
float yeuxFermeture(uint32_t t, bool lent) {
  if (t >= yeuxProchainClin) {
    yeuxDebutClin = t;
    yeuxProchainClin = t + (yeuxDouble ? 260 : 1800 + esp_random() % 3500);
    yeuxDouble = !yeuxDouble && (esp_random() % 4 == 0);
  }
  uint32_t D = lent ? 900 : 180, d = t - yeuxDebutClin;
  if (d >= D) return 0;
  return d < D / 2 ? d / (D / 2.0f) : (D - d) / (D / 2.0f);
}

void yeuxBouger(uint32_t t, bool vite, bool lent) {
  if (t >= yeuxProchainRegard) {        // un nouvel endroit à regarder, de temps en temps
    int r = esp_random() % 10;
    if (r < 4)      { yeuxCibleX = 0; yeuxCibleY = 0; }                       // droit devant (le plus souvent)
    else if (r < 6) { yeuxCibleX = -1; yeuxCibleY = 0; }                      // à gauche
    else if (r < 8) { yeuxCibleX = 1;  yeuxCibleY = 0; }                      // à droite
    else            { yeuxCibleX = (int)(esp_random() % 3) - 1; yeuxCibleY = (esp_random() % 2) ? -2 : 2; }   // en haut / en bas
    yeuxProchainRegard = t + (vite ? 250 + esp_random() % 300 : lent ? 2500 + esp_random() % 3000 : 900 + esp_random() % 2600);
  }
  if (t >= yeuxProchainPas) {           // les yeux glissent d'un pixel à la fois : ça fait vivant
    yeuxProchainPas = t + (vite ? 40 : 70);
    if (yeuxDX != yeuxCibleX) yeuxDX += yeuxCibleX > yeuxDX ? 1 : -1;
    if (yeuxDY != yeuxCibleY) yeuxDY += yeuxCibleY > yeuxDY ? 1 : -1;
  }
}

// Un oeil : coin haut gauche (x0, y0), taille W x H, vis = rangées encore ouvertes, forme = humeur du contour

void yeuxUnOeil(Adafruit_NeoPixel &m, int (*xy)(int, int), int cote, int x0, int y0, int W, int H, int vis, int forme) {
  uint32_t clair  = m.Color(YEUX_R, YEUX_G, YEUX_B);
  uint32_t sombre = m.Color(YEUX_R * 4 / 5, YEUX_G * 4 / 5, YEUX_B * 4 / 5);   // rayures d'écran
  int haut = (H - vis) / 2, bas = H - vis - haut;
  for (int j = 0; j < H; j++)
    for (int i = 0; i < W; i++) {
      if (j < haut || j >= H - bas) continue;
      int ext = (cote == 0) ? i : W - 1 - i;                   // 0 = côté extérieur, W-1 = côté du nez
      if (vis >= 3 && (i == 0 || i == W - 1) && (j == haut || j == H - bas - 1)) continue;        // coins arrondis
      if (forme == HUMEUR_CONTENT && (j >= H - 3 || (j == H - 4 && i >= 1 && i <= W - 2))) continue; // un arc : il sourit
      if (forme == HUMEUR_TRISTE  && j < 3 && ext < 3 - j) continue;        // coin extérieur tombe
      if (forme == HUMEUR_FACHE   && j < 3 && ext > W - 4 + j) continue;    // coin intérieur
      if (forme == HUMEUR_ENNUI   && j < H * 45 / 100) continue;            // paupières à moitié fermées
      int x = x0 + i, y = y0 + j;
      if (x < 0 || x > 15 || y < 0 || y > 15) continue;
      m.setPixelColor(xy(x, y), (j % 2 == 0) ? clair : sombre);
    }
}

void dessinerYeux(Adafruit_NeoPixel &m, int (*xy)(int, int), int humeur) {
  uint32_t t = millis();
  bool vite = (humeur == HUMEUR_PANIQUE), lent = (humeur == HUMEUR_ENNUI || humeur == HUMEUR_TRISTE);
  yeuxBouger(t, vite, lent);
  if (humeur == HUMEUR_TRISTE) yeuxCibleY = 2;                              // il regarde par terre
  if (humeur == HUMEUR_MEFIANT) { yeuxCibleX = ((t / 2500) % 2) ? 1 : -1; yeuxCibleY = 0; }   // de côté, et il tient
  if (humeur == HUMEUR_DORT) { yeuxCibleX = yeuxCibleY = 0; }
  float f = (humeur == HUMEUR_DORT) ? 1.0f : yeuxFermeture(t, humeur == HUMEUR_ENNUI);
  bool tremble = (humeur == HUMEUR_FACHE || humeur == HUMEUR_PANIQUE);
  if (tremble && t >= yeuxProchainTremble) { yeuxProchainTremble = t + (humeur == HUMEUR_PANIQUE ? 70 : 110); yeuxJX = (int)(esp_random() % 3) - 1; }
  if (!tremble) yeuxJX = 0;
  int saut = (humeur == HUMEUR_CONTENT && (t / 300) % 4 == 0) ? -1 : 0;     // heureux : il sautille
  int Hb = (humeur == HUMEUR_MEFIANT) ? 4 : 9;
  if (humeur == HUMEUR_ETONNE) { uint32_t q = t % 2600; Hb = q < 120 ? 13 : q < 900 ? 11 : 9; }   // ça grandit d'un coup
  for (int cote = 0; cote < 2; cote++) {
    int W = 7 - abs(yeuxDX), H = Hb;
    int x0 = (cote == 0 ? 0 : 9) + max(yeuxDX, 0) + yeuxJX;      // regard de côté : l'oeil glisse et s'affine d'un pixel
    if (humeur == HUMEUR_PANIQUE) { if (cote == 0) H = 12; else { H = 6; W = max(3, W - 2); x0 += 1; } }
    int y0 = (humeur == HUMEUR_DORT) ? 9 - H / 2 : 8 - H / 2 + yeuxDY + saut;
    int vis = max(1, H - (int)roundf(f * (H - 1)));            // pendant le clin il reste une fine ligne
    if (humeur == HUMEUR_CONTENT && cote == 1 && (t % 4000) < 450) vis = 1;   // clin d'oeil
    yeuxUnOeil(m, xy, cote, x0, y0, W, H, vis, humeur);
  }
  if (humeur == HUMEUR_DORT) {                                  // deux Z qui montent et s'effacent
    static const char *const ZED[4] = {"###", "..#", "#..", "###"};
    for (int k = 0; k < 2; k++) {
      float u = ((t + k * 1100) % 2200) / 2200.0f;
      int y = (int)roundf(6 - u * 7), x = 10 + (int)roundf(u * 3);
      uint32_t c = u < 0.75f ? m.Color(255, 210, 90) : m.Color(120, 90, 16);
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 3; i++)
          if (ZED[j][i] == '#' && x + i >= 0 && x + i < 16 && y + j >= 0 && y + j < 16) m.setPixelColor(xy(x + i, y + j), c);
    }
  }
}

int humeurActuelle() {
  uint32_t t = millis();
  if (reveActif) return HUMEUR_DORT;
  if ((int32_t)(surpriseJusqua - t) > 0) return HUMEUR_ETONNE;                 // réveillé en sursaut
  uint32_t depuis = tEtat > tDernierBouton ? tEtat : tDernierBouton;
  if (!demo && ecoule(depuis, t) > ENNUI_MS) return HUMEUR_ENNUI;
  if (etat == FIN) {
    if (humeurDebut != HUMEUR_REPOS && ecoule(tHumeur, t) < 3500) return humeurDebut;
    return humeurBase;
  }
  return HUMEUR_REPOS;
}

void dessinerJoueur() {
  if (CERVEAU_3D == 2 && etat == ACCUEIL) { dessiner3D(matJ, xyJ); return; }
  matJ.clear();
  switch (etat) {
    case CHOIX: {                        // le nom choisi, et des points pour la place dans la liste
      uint32_t c = matJ.Color(0, 200, 255);
      if (curseur < nbJoueurs)            nom35(joueurs[curseur].nom, c);
      else if (curseur == choixNouveau()) lettre35('+', 6, 5, matJ.Color(0, 220, 60));
      else                                lettre35('?', 6, 5, matJ.Color(255, 190, 0));
      int n = nbChoix(), x0 = 8 - n / 2;
      for (int i = 0; i < n; i++)
        matJ.setPixelColor(xyJ(x0 + i, 13), i == curseur ? matJ.Color(255, 255, 255) : matJ.Color(30, 30, 30));
      break;
    }
    case SAISIE: {                       // le nom en cours, la lettre à changer clignote
      bool vu = (millis() / 300) % 2;
      for (int i = 0; i < 3; i++)
        if (i != posSaisie || vu) lettre35(nomSaisie[i], 1 + i * 5, 5, i < posSaisie ? matJ.Color(0, 220, 60) : matJ.Color(0, 200, 255));
      for (int b = 0; b < 3; b++) matJ.setPixelColor(xyJ(1 + posSaisie * 5 + b, 11), matJ.Color(255, 255, 255));
      break;
    }
    case ACCUEIL: {                      // la Vie de Pixels
      if (YEUX_FIN && unePartieJouee) { dessinerYeux(matJ, xyJ, humeurActuelle()); break; }   // après la 1re partie, les yeux restent
      if (VIE_PIXELS) { dessinerVie(matJ, xyJ); break; }
      int decal = (millis() / 90) % TEXTE_LARGEUR;
      for (int x = 0; x < 16; x++) {
        int c = (decal + x) % TEXTE_LARGEUR - 16;
        if (c < 0) continue;
        int lettre = c / 6, sub = c % 6;
        if (lettre >= 6 || sub == 5) continue;
        for (int r = 0; r < 7; r++)
          if ((TEXTE[lettre][r] >> (4 - sub)) & 1)
            matJ.setPixelColor(xyJ(x, 4 + r), matJ.Color(120, 40, 255));
      }
      break;
    }
    case REFLECHIT: {                    // spirale : violette, ou orange en mode prudent
      int tete = (millis() / 70) % 16;
      for (int i = 0; i < 16; i++) {
        float a = i * 2 * PI / 16;
        int x = (int)roundf(7.5f + 6 * cosf(a));
        int y = (int)roundf(7.5f + 6 * sinf(a));
        int age = (tete - i + 16) % 16;
        if (age < 6) {
          uint8_t v = 255 - age * 40;
          matJ.setPixelColor(xyJ(x, y), prudent ? matJ.Color(v, v * 2 / 5, 0) : matJ.Color(v / 2, 0, v));
        }
      }
      break;
    }
    case VERROUILLE:                     // cadenas : son coup est choisi, mais caché
      icone(ICON_CADENAS, matJ.Color(150, 50, 255), 0);
      break;
    case REVELE:
      if (coupHinton == 0)      icone(ICON_PIERRE,  matJ.Color(130, 130, 140), matJ.Color(50, 50, 60));
      else if (coupHinton == 1) icone(ICON_FEUILLE, matJ.Color(210, 210, 190), matJ.Color(40, 80, 220));
      else                      icone(ICON_CISEAUX, matJ.Color(170, 185, 200), matJ.Color(230, 40, 40));
      // cadre du point de vue du joueur : vert = tu gagnes, rouge = Hinton gagne, jaune = égalité
      cadre(resHinton > 0 ? matJ.Color(255, 0, 0) : resHinton < 0 ? matJ.Color(0, 220, 60) : matJ.Color(255, 190, 0));
      break;
    case FIN: {
      if (YEUX_FIN && millis() - tEtat > (uint32_t)FIN_ICONE_MS * RALENTI) {     // les yeux de Hinton, vivants
        dessinerYeux(matJ, xyJ, humeurActuelle());
        break;
      }
      if (VIE_PIXELS && millis() - tEtat > (uint32_t)FIN_ICONE_MS * RALENTI) {   // en attendant la prochaine partie
        dessinerVie(matJ, xyJ);
        break;
      }
      float p = 0.55f + 0.45f * sinf(millis() / 200.0f);
      if (vHinton > vJoueur)      icone(ICON_H, matJ.Color(255 * p, 0, 0), 0);
      else if (vJoueur > vHinton) icone(ICON_TROPHEE, matJ.Color(255 * p, 190 * p, 0), 0);
      else                        icone(ICON_EGAL, matJ.Color(255 * p, 190 * p, 0), 0);
      break;
    }
  }
  matJ.show();
}


//  LA MATRICE DU CERVEAU  (ses neurones et sa mémoire)

int xyC(int x, int y) {
  int t;
  if (C_ROTATION == 90)       { t = x; x = 15 - y; y = t; }
  else if (C_ROTATION == 180) { x = 15 - x; y = 15 - y; }
  else if (C_ROTATION == 270) { t = x; x = y; y = 15 - t; }
  if (C_MIROIR_X) x = 15 - x;
  if (C_MIROIR_Y) y = 15 - y;
  if (C_SERPENTIN && (y & 1)) return y * 16 + (15 - x);
  return y * 16 + x;
}

// Un poids : vert = positif, violet = négatif, lumineux = fort. "signal" = la connexion sert en ce moment.
uint32_t couleurPoids(float w, bool signal) {
  float f = fabsf(w) / 2.5f;
  if (f > 1) f = 1;
  int v = signal ? 120 + (int)(135 * f) : 14 + (int)(86 * f);
  return (w >= 0) ? matC.Color(0, v, 0) : matC.Color(v, 0, v);
}

uint32_t couleurCoup(int k) {            // pierre = rouge, feuille = jaune, ciseaux = bleu (comme les boutons)
  return k == 0 ? matC.Color(230, 40, 40) : k == 1 ? matC.Color(240, 190, 0) : matC.Color(40, 90, 255);
}

// Le rêve sur la matrice cerveau : le réseau en violet, le souvenir rejoué en entrée,
// la bonne réponse qui clignote en orange, et une barre qui avance en bas
void dessinerReve() {
  matC.clear();
  uint32_t t = millis();
  float respire = 0.6f + 0.4f * sinf(t / 700.0f);                     // il respire doucement en dormant
  bool lecon = (reveProchain - t) < REVE_PAS_MS / 2;                   // 2e moitié du pas : la leçon
  for (int i = 0; i < N_IN; i++)
    matC.setPixelColor(xyC(i, 0), entree[i] > 0.5f ? matC.Color(200, 120, 255)
                                 : entree[i] < -0.5f ? matC.Color(200, 0, 80) : matC.Color(10, 0, 20));
  for (int j = 0; j < N_HID; j++) {
    int y = 2 + j;
    if (!eveille(j)) { matC.setPixelColor(xyC(9, y), matC.Color(9, 9, 9)); matC.setPixelColor(xyC(10, y), matC.Color(9, 9, 9)); continue; }
    for (int i = 0; i < N_IN; i++) matC.setPixelColor(xyC(i, y), couleurPoids(cv.w1[j][i], false));
    for (int k = 0; k < N_OUT; k++) matC.setPixelColor(xyC(12 + k, y), couleurPoids(cv.w2[k][j], false));
    int v = (int)((30 + 200 * cache[j]) * respire);
    uint32_t n = matC.Color(v / 2, 0, v);                              // neurones violets : il rêve
    matC.setPixelColor(xyC(9, y), n);
    matC.setPixelColor(xyC(10, y), n);
  }
  for (int k = 0; k < N_OUT; k++) {
    uint32_t c = matC.Color(0, 0, 40);
    if (lecon && k == reveCoup) c = matC.Color(255, 90, 0);            // la bonne réponse du souvenir
    else c = matC.Color((int)(120 * sortie[k]), 0, (int)(200 * sortie[k]));
    matC.setPixelColor(xyC(12 + k, 11), c);
  }
  int fait = REVE_LECONS > 0 ? reveFaites * 16 / REVE_LECONS : 0;      // ligne 15 : où il en est de son rêve
  for (int x = 0; x < 16; x++) matC.setPixelColor(xyC(x, 15), x < fait ? matC.Color(120, 0, 200) : matC.Color(8, 0, 14));
  matC.show();
}

void dessinerCerveau() {
  if (reveActif) { dessinerReve(); return; }
  if (CERVEAU_3D && etat == ACCUEIL) { dessiner3D(matC, xyC); return; }   // en attendant START
  matC.clear();
  const uint32_t ORANGE = matC.Color(255, 90, 0), REPOS = matC.Color(0, 0, 60);
  uint32_t t = (millis() - tEtat) / RALENTI;
  bool enJeu = (etat == REFLECHIT || etat == VERROUILLE || etat == REVELE);
  bool fini  = (etat == REVELE && t >= 2100);            // la leçon est terminée : retour au repos

  // Le déroulé ralenti : le signal avance (REFLECHIT), puis l'erreur revient (REVELE)
  bool w1Signal = (etat == REFLECHIT && t >= 300 && t < 700);
  int  nCache = 0;                                       // neurones cachés déjà allumés
  if (etat == REFLECHIT && t >= 700) nCache = min(N_HID, (int)((t - 700) / 60) + 1);
  if (etat == VERROUILLE || (etat == REVELE && !fini)) nCache = N_HID;
  bool w2Signal      = (etat == REFLECHIT && t >= 1180 && t < 1480);
  bool sortiesOn     = (etat == REFLECHIT && t >= 1480) || etat == VERROUILLE;
  bool barres        = (etat == REVELE);                 // ce qu'il croyait : montré APRÈS ton coup seulement
  bool apprendSortie = (etat == REVELE && t >= 700 && t < 1200);
  bool apprendCache  = (etat == REVELE && t >= 1200 && t < 1600);
  bool apprendW1     = (etat == REVELE && t >= 1600 && t < 2100);

  // Ligne 0 : les 8 entrées
  for (int i = 0; i < N_IN; i++) {
    uint32_t c = matC.Color(0, 0, 35);
    if (enJeu && !fini) {
      if (entree[i] > 0.5f)       c = matC.Color(220, 220, 220);   // oui
      else if (entree[i] < -0.5f) c = matC.Color(230, 0, 0);       // le contraire
      else                        c = matC.Color(0, 0, 14);
    }
    matC.setPixelColor(xyC(i, 0), c);
  }

  // Lignes 2 à 9 : un neurone caché par ligne
  for (int j = 0; j < N_HID; j++) {
    int y = 2 + j;
    uint32_t neurone = REPOS;
    if (!eveille(j)) {
      neurone = matC.Color(9, 9, 9);                     // endormi : sa mémoire est éteinte
    } else {
      for (int i = 0; i < N_IN; i++) {
        bool actif = fabsf(entree[i]) > 0.5f;
        matC.setPixelColor(xyC(i, y), (apprendW1 && actif) ? ORANGE : couleurPoids(cv.w1[j][i], w1Signal && actif));
      }
      for (int k = 0; k < N_OUT; k++)
        matC.setPixelColor(xyC(12 + k, y), apprendSortie ? ORANGE : couleurPoids(cv.w2[k][j], w2Signal));
      if (j < nCache) {
        int v = 40 + (int)(215 * cache[j]);              // plus il est sûr, plus il brille
        neurone = matC.Color(v, v, v);
      }
      if (apprendCache) neurone = ORANGE;
    }
    if (j == etoile && etat == REVELE && t < 700 && (millis() / 120) % 2)
      neurone = matC.Color(255, 220, 0);                 // le neurone vedette clignote en jaune
    if (j == animNeurone) {                              // réveil : clignote ; endormissement : s'éteint
      uint32_t dt = millis() - animDebut;
      if (dt > 3000) animNeurone = -1;
      else if (animReveil) neurone = (dt / 150) % 2 ? matC.Color(0, 255, 255) : matC.Color(255, 255, 255);
      else neurone = matC.Color(0, 0, 200 - dt * 190 / 3000);
    }
    matC.setPixelColor(xyC(9, y), neurone);
    matC.setPixelColor(xyC(10, y), neurone);
  }

  // Ligne 11 : les 3 sorties, et leurs barres en dessous
  for (int k = 0; k < N_OUT; k++) {
    uint32_t c = REPOS;
    if (sortiesOn) c = matC.Color(150, 150, 150);
    if (barres) c = couleurCoup(k);
    if (apprendSortie) c = ORANGE;
    matC.setPixelColor(xyC(12 + k, 11), c);
    if (barres) {
      float pousse = t < 500 ? t / 500.0f : 1.0f;
      int n = (int)(sortie[k] * 4 * pousse + 0.5f);
      for (int r = 0; r < n; r++) matC.setPixelColor(xyC(12 + k, 12 + r), couleurCoup(k));
    }
  }

  // Ligne 12 : mode prudent (un point orange qui court)
  if (prudent && enJeu) matC.setPixelColor(xyC((millis() / 120) % 10, 12), ORANGE);

  // Ligne 14 : les 10 dernières manches (vert = tu as gagné, rouge = Hinton, jaune = égalité)
  for (int i = 0; i < histoN; i++)
    matC.setPixelColor(xyC(i, 14), histo[i] > 0 ? matC.Color(200, 0, 0)
                                  : histo[i] < 0 ? matC.Color(0, 180, 50) : matC.Color(200, 150, 0));
  matC.show();
}


//  L'ÉCRAN DU SCORE  (un fil : TX 17 -> IO22 de l'écran)

void envoyerEcran() {
  char ligne[160];
  bool montrer = (etat == REVELE || etat == FIN);        // le coup de Hinton et ce qu'il pensait ne partent
                                                         // qu'à la révélation : l'écran ne peut pas tricher
  int eJ = -1, eH = -1;                                  // ce qu'il sait (ses entrées), en clair
  for (int k = 0; k < 3; k++) {
    if (entree[k] > 0.5f) eJ = k;
    if (entree[3 + k] > 0.5f) eH = k;
  }
  int n = snprintf(ligne, sizeof(ligne),
                   "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%lu,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%d,%s",
                   (int)etat, manche, vHinton, vJoueur, nuls, montrer ? coupHinton : -1, coupJoueur,
                   resHinton, prudent ? 1 : 0, (int)cv.eveilles,
                   (unsigned long)totManches, (unsigned long)totHinton,
                   montrer ? prediction : -1,
                   montrer ? pourcent(sortie, 0) : -1, montrer ? pourcent(sortie, 1) : -1,
                   montrer ? pourcent(sortie, 2) : -1,
                   montrer ? pAvant : -1, montrer ? pApres : -1, montrer ? etoile : -1,
                   eJ, eH, (int)entree[6], (int)entree[7], demo, nbManches(),
                   joueurActif, nbJoueurs, nouveauPossible() ? 1 : 0, curseur, nomSaisie, posSaisie, evenement);
  uint8_t somme = 0;                                     // petite somme de contrôle
  for (int i = 0; i < n; i++) somme ^= (uint8_t)ligne[i];
  char trame[176];
  snprintf(trame, sizeof(trame), "$%s*%02X\n", ligne, somme);
  Serial2.print(trame);
}

// La table des scores part vers l'écran, un joueur à la fois : $J,numéro,nom,parties,manches,victoires,défaites,record
void envoyerJoueur(int k) {
  if (k >= nbJoueurs) return;
  const Joueur &j = joueurs[k];
  char ligne[64];
  int n = snprintf(ligne, sizeof(ligne), "J,%d,%s,%u,%u,%u,%u,%u", k, j.nom, j.parties, j.manches,
                   j.victoires, j.defaites, j.record);
  uint8_t somme = 0;
  for (int i = 0; i < n; i++) somme ^= (uint8_t)ligne[i];
  char trame[80];
  snprintf(trame, sizeof(trame), "$%s*%02X\n", ligne, somme);
  Serial2.print(trame);
}

//Demarage et boucle

bool     dernierEtatBtn[4] = {true, true, true, true};
uint32_t tRebond[4] = {0, 0, 0, 0};
uint32_t tStart = 0, tImage = 0, tEcran = 0;
bool     startTenu = false, resetFait = false;
bool     tenu[3] = {false, false, false};                // PIERRE, FEUILLE (démo) et CISEAUX (effacer) maintenus
uint32_t tAppui[3] = {0, 0, 0};
uint32_t tTable = 0;
int      prochainJoueur = 0;
int      sonEtape = 0;                 // le DFPlayer

void reveVerifier(uint32_t maintenant) {
  bool calme = !demo && (etat == ACCUEIL || etat == FIN) && !startTenu && !tenu[0] && !tenu[1] && !tenu[2];
  if (reveActif) {
    if (!calme) { reveFinir(true); return; }
    if (maintenant >= reveProchain) {
      reveProchain = maintenant + REVE_PAS_MS;
      reveEtape();
      if (reveFaites >= REVE_LECONS) reveFinir(false);
    }
    return;
  }
  if (!REVE_ACTIF || !calme || !reveAFaire || journalN < REVE_MIN) return;
  uint32_t depuis = tEtat > tDernierBouton ? tEtat : tDernierBouton;
  if (ecoule(depuis, maintenant) > REVE_APRES_MS) reveCommencer();
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, -1, PIN_TX_ECRAN);
  Serial1.begin(9600, SERIAL_8N1, -1, PIN_TX_SON);       // le DFPlayer
  for (int i = 0; i < 4; i++) {
    pinMode(BTN[i], INPUT_PULLUP);
    pinMode(LED[i], OUTPUT);
  }

  prefs.begin("hinton", false);
  if (prefs.getBytesLength("cv") == sizeof(cv)) prefs.getBytes("cv", &cv, sizeof(cv));
  else cerveauNeuf();
  if (!MODE_ADAPTATIF) cv.eveilles = 0xFF;
  totManches = prefs.getUInt("tm", 0);
  totHinton  = prefs.getUInt("th", 0);
  nbJoueurs  = prefs.getUInt("nbj", 0);
  if (nbJoueurs > MAX_JOUEURS || prefs.getBytesLength("joueurs") != sizeof(joueurs)) nbJoueurs = 0;
  else prefs.getBytes("joueurs", joueurs, sizeof(joueurs));
  if (prefs.getBytesLength("jr") == sizeof(journal)) {
    prefs.getBytes("jr", journal, sizeof(journal));
    journalN = constrain((int)prefs.getUInt("jn", 0), 0, JOURNAL_MAX);
    journalPos = constrain((int)prefs.getUInt("jp", 0), 0, JOURNAL_MAX - 1);
  }
  totReves = prefs.getUInt("rv", 0);
  joueurActif = prefs.getUInt("dernier", 255);
  if (joueurActif >= nbJoueurs) joueurActif = -1;

  matJ.begin(); matJ.setBrightness(LUM_JOUEUR);
  matC.begin(); matC.setBrightness(LUM_CERVEAU);

  Serial.printf("Hinton est prêt : %lu leçons en mémoire, %d neurones cachés éveillés, %d souvenirs à rêver\n",
                (unsigned long)cv.lecons, nbEveilles(), journalN);
  if (TEST_BOUTONS) {
    int r = esp_reset_reason();                          // pourquoi la carte vient de redémarrer ?
    const char* cause = r == ESP_RST_POWERON  ? "mise sous tension, bouton EN, ou coupure / faux contact sur EN, 3V3 ou GND"
                      : r == ESP_RST_EXT      ? "bouton EN / reset"
                      : r == ESP_RST_SW       ? "téléversement ou redémarrage voulu"
                      : r == ESP_RST_BROWNOUT ? "BAISSE DE TENSION ! (alimentation ou faux contact sur le 5 V)"
                      : r == ESP_RST_PANIC    ? "PLANTAGE DU PROGRAMME (bug : me montrer les lignes au-dessus)"
                      : (r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT) ? "PROGRAMME BLOQUÉ (bug)"
                      : "autre";
    Serial.printf("=== HINTON DÉMARRE - cause : %s (code %d) ===\n", cause, r);
    if (LED_CARTE_ACTIVE) { pinMode(LED_CARTE, OUTPUT); digitalWrite(LED_CARTE, LOW); }
    Serial.println("=== TEST DES BOUTONS : appuie sur chaque bouton, il doit s'écrire ici ===");
    for (int i = 0; i < 4; i++) {
      bool appuye = digitalRead(BTN[i]) == LOW;
      Serial.printf("  %-8s (GPIO %d) : %s\n", NOM_BTN[i], BTN[i],
                    appuye ? "APPUYÉ dès le démarrage ! (fil coincé à la masse ?)" : "relâché, OK");
    }
  }
}

void loop() {
  uint32_t maintenant = millis();

  // ---- Boutons (anti-rebond 30 ms)
  for (int i = 0; i < 4; i++) {
    bool s = digitalRead(BTN[i]);
    if (s != dernierEtatBtn[i] && maintenant - tRebond[i] > 30) {
      tRebond[i] = maintenant;
      dernierEtatBtn[i] = s;
      tDernierBouton = maintenant;
      if (reveActif) { reveFinir(true); surpriseJusqua = maintenant + 1200; }   // un bouton le réveille en sursaut
      if (TEST_BOUTONS)
        Serial.printf("Bouton %s (GPIO %d) %s\n", NOM_BTN[i], BTN[i], s == LOW ? "appuyé" : "relâché");
      if (s == LOW) {
        if (i < 3) { tenu[i] = true; tAppui[i] = maintenant; }
        if (etat == CHOIX || etat == SAISIE) jouerSon(SON_CLIC);
        if (etat == CHOIX && i < 2) {                    // "Qui joue ?" : précédent / suivant
          curseur = (curseur + (i == 0 ? nbChoix() - 1 : 1)) % nbChoix();
          tEtat = maintenant;
          ecranAJour = false;
        } else if (etat == SAISIE && i < 2) {
          changerLettre(i == 0 ? -1 : 1);
        } else if (etat == SAISIE && i == 2) {
          lettreSuivante();
        }
        if (i == 3) {
          startTenu = true; tStart = maintenant; resetFait = false;
          if (etat == ACCUEIL || etat == FIN) ouvrirChoix();
          else if (etat == CHOIX) validerChoix();
          else if (etat == SAISIE) validerNom();
          else if (demo) {                               // START pendant la démo : on l'arrête
            quitterDemo();
            etat = ACCUEIL;
            leds(0, 0, 0, 2);
            ecranAJour = false;
          }
        } else if (etat == VERROUILLE && !demo) {
          joueurJoue(i);
        }
      } else if (i == 3) {
        startTenu = false;
      } else {
        if (i == 2 && tenu[2] && etat == CHOIX) validerChoix();   // CISEAUX relâché vite : valider
        tenu[i] = false;
      }
    }
  }
  if (TEST_BOUTONS && LED_CARTE_ACTIVE) {                // LED de la carte : allumée si au moins un bouton est enfoncé
    bool unAppui = false;
    for (int i = 0; i < 4; i++) if (dernierEtatBtn[i] == LOW) unAppui = true;
    digitalWrite(LED_CARTE, unAppui ? HIGH : LOW);
  }
  if (startTenu && !resetFait && ecoule(tStart, maintenant) > RESET_MS) {
    resetFait = true;
    toutOublier();
  }

  for (int i = 0; i < 2; i++)
    if (tenu[i] && (etat == ACCUEIL || etat == FIN) && ecoule(tAppui[i], maintenant) > DEMO_APPUI_MS) {
      tenu[i] = false;
      lancerDemo(i + 1);
    }
  if (tenu[2] && etat == CHOIX && ecoule(tAppui[2], maintenant) > EFFACER_MS) {
    tenu[2] = false;                                     // CISEAUX maintenu 3 s : effacer ce joueur
    effacerJoueur(curseur);
  }
  if (tenu[2] && etat != CHOIX) tenu[2] = false;
  if ((etat == CHOIX || etat == SAISIE) && ecoule(tEtat, maintenant) > CHOIX_MAX_MS) {
    etat = ACCUEIL;                                      // personne ne choisit : retour à l'accueil
    if (TEST_BOUTONS) Serial.println("Aucun bouton depuis 60 s : retour à l'accueil (normal, pas une panne)");
    leds(0, 0, 0, 2);
    ecranAJour = false;
  }

  // Le son au démarrage
 
  if (sonEtape == 0 && maintenant > 2500) { sonEtape = 1; if (SON_ACTIF) sonCommande(0x06, SON_VOLUME); }
  if (sonEtape == 1 && maintenant > 2800) { sonEtape = 2; if (SON_ACTIF) sonCommande(0x06, SON_VOLUME); }
  if (sonEtape == 2 && maintenant > 3100) { sonEtape = 3; jouerSon(SON_BONJOUR); }

  //  Le déroulé de la partie
  if (etat == REFLECHIT && ecoule(tEtat, maintenant) > (uint32_t)THINK_MS * RALENTI) verrouiller();
  if (demo && etat == VERROUILLE && ecoule(tEtat, maintenant) > (uint32_t)DEMO_COUP_MS * RALENTI) joueurJoue(coupRobot());
  if (etat == REVELE && ecoule(tEtat, maintenant) > (uint32_t)REVEAL_MS * RALENTI) {
    if (manche >= nbManches()) finPartie();
    else debutManche();
  }
  if (DEMO_EN_BOUCLE && demo && etat == FIN && !tenu[0] && !tenu[1] && !startTenu
      && ecoule(tEtat, maintenant) > (uint32_t)DEMO_PAUSE_FIN_MS * RALENTI) {
    lancerDemo(demo);                                    // la démo tourne en boucle, sans jamais se mettre en pause
  }
  if (evenementJusqua && maintenant >= evenementJusqua) {
    evenementJusqua = 0;
    evenement[0] = 0;
    ecranAJour = false;
  }

  // Le rêve, quand personne ne joue
  reveVerifier(maintenant);

  // LEDs des boutons
  bool clignote = (maintenant / 250) % 2;
  for (int i = 0; i < 4; i++)
    digitalWrite(LED[i], ledMode[i] == 1 || (ledMode[i] == 2 && clignote));

  // Les deux matrices, 20 images par seconde
  if (maintenant - tImage >= 50) {
    tImage = maintenant;
    dessinerJoueur();
    dessinerCerveau();
  }

  // L'écran : à chaque changement, et de toute façon 2 fois par seconde
  if (!ecranAJour || maintenant - tEcran >= 500) {
    tEcran = maintenant;
    ecranAJour = true;
    envoyerEcran();
  }
  if (nbJoueurs && maintenant - tTable >= 150) {        // la table des scores, un joueur toutes les 150 ms
    tTable = maintenant;
    prochainJoueur = (prochainJoueur + 1) % nbJoueurs;
    envoyerJoueur(prochainJoueur);
  }
}
