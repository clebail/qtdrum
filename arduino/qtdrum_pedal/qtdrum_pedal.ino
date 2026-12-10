// Pédalier Bluetooth pour qtdrum — ESP32-C3 SuperMini
//
// La carte se présente comme un clavier Bluetooth (BLE HID). Chaque pédale envoie une
// touche F13 à F18, que l'on assigne ensuite dans qtdrum > Options (clic dans le champ,
// puis appui sur la pédale).
//
// Dépendances :
//   - Cartes « esp32 » d'Espressif (gestionnaire de cartes), carte « ESP32C3 Dev Module »
//   - Bibliothèque Bounce2 (Thomas O Fredericks)
// La partie Bluetooth utilise la bibliothèque BLE fournie avec les cartes esp32 (API v4.0,
// cartes esp32 >= 4.0.0) : rien d'autre à installer.

#include <Arduino.h>
#include <BLE.h>
#include <hid/HIDTypes.h>
#include <Bounce2.h>

// ---------------------------------------------------------------- Réglages

#define DEVICE_NAME         "qtdrum pedal"
#define DEVICE_MANUFACTURER "qtdrum"
#define DEBOUNCE_MS         15
#define ADDRESS_VARIANT     0x05    // à changer pour que l'ordinateur voie un nouvel appareil
#define LED_PIN             8       // LED bleue de la SuperMini (active à l'état bas)

// Codes de touche HID (Usage Page 0x07). F14 et F15 sont évitées : macOS s'en sert pour la luminosité.
#define HID_KEY_F13         0x68
#define HID_KEY_F16         0x6B
#define HID_KEY_F17         0x6C
#define HID_KEY_F18         0x6D

struct SPedal {
    uint8_t pin;        // GPIO : éviter 2, 8 et 9 (broches de démarrage / LED / BOOT)
    uint8_t key;
    const char *action; // pour mémoire : action à lui assigner dans qtdrum
};

static const SPedal pedals[] = {
    { 3, HID_KEY_F13, "Lecture / arrêt" },
    { 4, HID_KEY_F16, "Tempo +" },
    { 5, HID_KEY_F17, "Tempo -" },
    { 6, HID_KEY_F18, "Recommencer la boucle" },
};
static const uint8_t NB_PEDALS = sizeof(pedals) / sizeof(pedals[0]);

// ---------------------------------------------------------------- HID

#define KEYBOARD_REPORT_ID  0x01

// Descripteur standard d'un clavier : 1 octet de modificateurs, 1 réservé, 6 touches.
static const uint8_t reportMap[] = {
    USAGE_PAGE(1),      0x01,               // Generic Desktop
    USAGE(1),           0x06,               // Keyboard
    COLLECTION(1),      0x01,               // Application
    REPORT_ID(1),       KEYBOARD_REPORT_ID,
    USAGE_PAGE(1),      0x07,               //   Keyboard / Keypad
    USAGE_MINIMUM(1),   0xE0,               //   Modificateurs (Ctrl, Shift, Alt, GUI)
    USAGE_MAXIMUM(1),   0xE7,
    LOGICAL_MINIMUM(1), 0x00,
    LOGICAL_MAXIMUM(1), 0x01,
    REPORT_SIZE(1),     0x01,
    REPORT_COUNT(1),    0x08,
    HIDINPUT(1),        0x02,               //   Data, Var, Abs
    REPORT_COUNT(1),    0x01,               //   Octet réservé
    REPORT_SIZE(1),     0x08,
    HIDINPUT(1),        0x01,               //   Const
    REPORT_COUNT(1),    0x06,               //   6 touches simultanées
    REPORT_SIZE(1),     0x08,
    LOGICAL_MINIMUM(1), 0x00,
    LOGICAL_MAXIMUM(1), 0x73,               //   Jusqu'à F24 (0x73). Sur un octet, 0xFF vaudrait -1 :
    USAGE_PAGE(1),      0x07,               //   descripteur invalide, refusé par macOS
    USAGE_MINIMUM(1),   0x00,
    USAGE_MAXIMUM(1),   0x73,
    HIDINPUT(1),        0x00,               //   Data, Array, Abs
    END_COLLECTION(0)
};

static BLECharacteristic inputReport;
static Bounce2::Button buttons[NB_PEDALS];
static volatile bool connected = false;
static volatile uint16_t connHandle = 0;
static volatile uint32_t securityAt = 0;  // instant où demander l'appairage (0 : rien à faire)

static void sendKeyReport(uint8_t key) {
    uint8_t report[8] = { 0, 0, key, 0, 0, 0, 0, 0 };

    inputReport.setValue(report, sizeof(report));
    inputReport.notify();
}

// Appui bref (enfoncée puis relâchée aussitôt) : si la touche restait enfoncée pendant que
// la pédale est tenue, l'ordinateur la répéterait et qtdrum ferait lecture/arrêt en boucle.
static void tapKey(uint8_t key) {
    sendKeyReport(key);
    delay(10);
    sendKeyReport(0);
}

// ---------------------------------------------------------------- Programme

void setup() {
    Serial.begin(115200);

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH);    // éteinte

    for(uint8_t i=0;i<NB_PEDALS;i++) {
        buttons[i].attach(pedals[i].pin, INPUT_PULLUP);  // pédale entre la broche et GND
        buttons[i].interval(DEBOUNCE_MS);
        buttons[i].setPressedState(LOW);
    }

    BTStatus status = BLE.begin(DEVICE_NAME);
    if(!status) {
        Serial.printf("Échec d'initialisation du Bluetooth : %s\n", status.toString());
        while(true) {
            delay(1000);
        }
    }

    // Adresse « aléatoire statique », fixe pour cette carte (tirée de son adresse MAC) mais
    // distincte de l'adresse publique : le Mac la voit comme un appareil neuf, sans souvenir
    // d'un ancien appairage. Changer ADDRESS_VARIANT donne une nouvelle adresse si besoin.
    {
        uint64_t mac = ESP.getEfuseMac();
        char addr[18];
        snprintf(addr, sizeof(addr), "%02X:%02X:%02X:%02X:%02X:%02X",
                 (uint8_t)(((mac >> 40) & 0xFF) | 0xC0),    // 2 bits de poids fort à 1 : aléatoire statique
                 (uint8_t)((mac >> 32) & 0xFF), (uint8_t)((mac >> 24) & 0xFF),
                 (uint8_t)((mac >> 16) & 0xFF), (uint8_t)((mac >> 8) & 0xFF),
                 (uint8_t)((mac & 0xFF) ^ ADDRESS_VARIANT));
        BTStatus st = BLE.setOwnAddress(BTAddress(addr));
        if(st) {
            st = BLE.setOwnAddressType(BTAddress::Random);
        }
        Serial.printf("Adresse Bluetooth : %s (%s)\n", addr, st ? "ok" : st.toString());
    }

    // Appairage avec mémorisation (« bonding ») : la reconnexion est automatique ensuite.
    // bonding = oui, MITM = non (pas d'écran ni de clavier pour un code), Secure Connections = non :
    // macOS refuse l'appairage d'un clavier ESP32-C3 avec Secure Connections (Android l'accepte).
    BLESecurity security = BLE.getSecurity();
    security.setAuthenticationMode(true, false, false);

    security.onAuthenticationComplete([](const BLEConnInfo &conn, bool success) {
        securityAt = 0;
        Serial.printf("Appairage %s (chiffré : %d, mémorisé : %d)\n",
                      success ? "réussi" : "échoué", conn.isEncrypted(), conn.isBonded());
    });
    Serial.printf("Ordinateurs mémorisés : %u\n", (unsigned)security.getBondedDevices().size());

    BLEServer server = BLE.createServer();
    server.onConnect([](BLEServer, const BLEConnInfo &conn) {
        connected = true;
        connHandle = conn.getHandle();
        // Demander l'appairage un peu après la connexion : macOS ne le lance pas toujours de
        // lui-même, et refuse une demande faite pendant qu'il découvre encore les services.
        securityAt = millis() + 1500;
        if(securityAt == 0) {
            securityAt = 1;
        }
        Serial.println("Connecté");
    });
    server.onDisconnect([](BLEServer, const BLEConnInfo &, uint8_t reason) {
        connected = false;
        securityAt = 0;
        Serial.printf("Déconnecté (raison 0x%02X)\n", reason);
        // Se rendre de nouveau visible pour que l'ordinateur puisse se reconnecter.
        BLE.startAdvertising();
    });

    BLEHIDDevice hid(server);
    hid.manufacturer(DEVICE_MANUFACTURER);
    // PnP : source USB-IF, identifiants vendeur / produit, version.
    hid.pnp(0x02, 0xE502, 0xA111, 0x0210);
    // HID Info : pas de pays, drapeaux bit 0 = RemoteWake, bit 1 = NormallyConnectable
    // (0x01 ne mettait que RemoteWake, contrairement à ce qu'annonçait le commentaire).
    hid.hidInfo(0x00, 0x02);
    hid.reportMap(reportMap, sizeof(reportMap));
    inputReport = hid.inputReport(KEYBOARD_REPORT_ID);

    // La bibliothèque laisse les caractéristiques HID ouvertes (non chiffrées) : rien n'oblige
    // alors l'ordinateur à s'appairer, et sans appairage mémorisé il ne se reconnecte jamais tout
    // seul. Comme un vrai clavier, on exige le chiffrement sur la description du clavier et sur
    // les frappes : l'ordinateur lance lui-même l'appairage en les lisant, puis réutilise les clés
    // mémorisées à chaque reconnexion. En secours, la pédale redemande l'appairage 1,5 s après la
    // connexion (voir loop()) : plus tôt, macOS refuse la demande pendant qu'il découvre les services.
    hid.hidService().getCharacteristic(BLEUUID((uint16_t)0x2A4B)).setPermissions(BLEPermission::ReadEncrypted);
    inputReport.setPermissions(BLEPermission::ReadEncrypted);
    for(BLEDescriptor desc : inputReport.getDescriptors()) {
        if(desc.getUUID() == BLEUUID((uint16_t)0x2902)) {  // abonnement aux notifications
            desc.setPermissions(BLEPermission::ReadOpen | BLEPermission::WriteEncrypted);
        }
    }
    hid.setBatteryLevel(100);
    server.start();

    // Le service HID est ajouté automatiquement à l'annonce.
    BLEAdvertising advertising = BLE.getAdvertising();
    advertising.setAppearance(BLE_APPEARANCE_HID_KEYBOARD);
    advertising.setScanResponse(true);
    advertising.start();

    Serial.println("qtdrum pedal : en attente de connexion Bluetooth");
}

void loop() {
    if(securityAt != 0 && (int32_t)(millis() - securityAt) >= 0) {
        securityAt = 0;
        BTStatus st = BLE.getSecurity().startSecurity(connHandle);
        Serial.printf("Demande d'appairage : %s\n", st ? "envoyée" : st.toString());
    }

    // LED : clignote tant que l'ordinateur n'est pas connecté, allumée une fois connecté.
    digitalWrite(LED_PIN, connected ? LOW : ((millis() / 500) % 2 ? LOW : HIGH));

    for(uint8_t i=0;i<NB_PEDALS;i++) {
        buttons[i].update();

        if(buttons[i].pressed()) {
            Serial.printf("Pédale %u (%s)\n", i + 1, pedals[i].action);
            if(connected) {
                tapKey(pedals[i].key);
            }
        }
    }

    delay(1);
}
