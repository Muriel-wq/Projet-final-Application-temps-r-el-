# Feux de circulation ATR

## Compilation et televersement

Depuis le dossier du projet :

```powershell
pio run
pio run -t buildfs
```

Le moniteur serie utilise COM4 a 115200 bauds. Pour televerser le programme et
les fichiers Web, les commandes PlatformIO sont `pio run -t upload` et
`pio run -t uploadfs`. Le televersement et les essais sur la maquette ne sont
pas effectues par la compilation.

## Fonctionnement

- La sequence comprend la fleche protegee Ouest/Est, les verts et jaunes, et
  une phase tout rouge d'une seconde aux transitions.
- PB0/PB2 demandent l'axe Ouest/Est; PB1/PB3 demandent l'axe Nord/Sud.
- PB4/PB6 reduisent uniquement le vert Ouest/Est deja actif a 1,5 s au plus;
  PB5/PB7 font de meme pour le vert Nord/Sud.
- GPIO47 pilote un piezo passif : bip lent pendant la marche pietonne, plus
  rapide pendant le clignotement de fin de passage, silencieux au rouge.
- La page Web affiche le compte a rebours de marche et de fin de passage pour
  chaque traverse pietonne avec des chiffres a sept segments.
- Les modes urgence et conflit mettent tous les feux au rouge. L'urgence se
  termine par une seconde commande; le conflit et le defaut watchdog exigent
  une reinitialisation.
- Le moniteur serie rapporte les phases, les demandes, les reductions et les
  changements de mode.

## Interface Web

Sans configuration locale, le point d'acces `Feux-ATR` utilise un mot de passe
aleatoire genere a chaque demarrage et affiche dans le moniteur serie COM4.
Pour choisir des valeurs permanentes, copier `include/wifi_secrets.h.example`
vers `include/wifi_secrets.h` et les modifier. Le fichier contenant les
valeurs locales est ignore par Git.

Apres configuration, generer et televerser l'image LittleFS avec
`pio run -t buildfs` et `pio run -t uploadfs`. Les commandes Web permettent
d'activer/desactiver l'urgence, de simuler un conflit, de reinitialiser le
systeme et de tester le watchdog logiciel.

Le watchdog logiciel surveille la tache d'intersection; le watchdog materiel
est configure a 15 secondes et peut redemarrer l'ESP32 si une tache surveillee
ne reprend pas son execution.

## Cablage securite et accessibilite

Les boutons conflit, urgence et reinitialisation sont affectes a GPIO40, GPIO41
et GPIO42 (J3 broches 9, 8 et 7). Pour activer les interruptions, raccorder
chaque bouton entre son GPIO et GND; les entrees utilisent une resistance
interne pull-up. Ne pas utiliser ces GPIO avec un JTAG externe. La carte ne
peut pas etre testee electriquement ici.
Raccorder un piezo passif entre GPIO47 et GND. Un haut-parleur ou buzzer qui
demande plus de courant qu'une sortie GPIO doit etre pilote par un transistor.
La correspondance des broches suit le [guide officiel ESP32-S3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitm-1/user_guide.html#j3).

## Validation restante

Le build ne prouve pas le comportement electrique. Tester sur la maquette les
huit boutons, le tout-rouge, les deux modes de securite, le defaut simule du
watchdog, le buzzer et le compte a rebours Web. Televerser egalement l'image
LittleFS (`pio run -t uploadfs`) pour actualiser la page. Ajouter les noms des
auteurs, le schema et le rapport demandes par le cours avant la remise.
