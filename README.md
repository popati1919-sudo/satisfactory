# Factory Crisis — alpha 0.2.1
Mod Satisfactory en développement. Configuration : difficulté hard, événement toutes les 15 minutes de jeu, usure activée, aucune destruction permanente, supervision Web, logique serveur autoritaire.

## Contenu
- Module natif Unreal : détection des fabricants, usure, sélection aléatoire pondérée de pannes/surchauffes/incidents électriques, récupération après durée limitée, export JSON toutes les 5 secondes.
- Dashboard local authentifié : machines, usure, événement actif, historique récent, état de connexion.
- Les effets réels sur les machines sont expérimentaux et désactivés par défaut (voir ci-dessous). Sans effets, les incidents sont simulés sur les machines détectées. Les trois types d'incident utilisent pour le moment le même effet de pause. Aucune destruction, aucun changement de stock.
- Exécution uniquement sur l'hôte/serveur, pas de duplication côté client. La compatibilité multijoueur reste à tester. Usure persistante par profil explicitement nommé (une partie par profil ; identifiants d'acteurs à valider en jeu).
- Pas encore de production/min, puissance, interface en jeu, réparations en jeu avec coût, convoyeurs, météorites ou bonus réels.

## Compiler le mod
1. Installer le Starter Project et Unreal Engine CSS correspondant exactement à votre version du jeu/SML : https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/index.html
2. Copier Mods/FactoryCrisis dans le dossier Mods du Starter Project. Cible actuelle : SML v3.12.1, jeu CL520140, Unreal CSS >=5.6.1-css-87. Vérifier la version réellement installée avant compilation.
3. Générer les fichiers de projet, compiler le module puis utiliser Alpakit Development. Pour distribuer, utiliser Alpakit Release (Windows, Windows Server, Linux Server selon besoins).
4. Tester sur une copie de sauvegarde. Les effets réels s'activent uniquement en ajoutant -FactoryCrisisExperimentalEffects à la ligne de commande du jeu/serveur. Une pause sauvegardée pendant un crash peut nécessiter une remise en marche manuelle. Ne pas activer sur une sauvegarde importante avant validation. Les méthodes de pause sont vérifiées à l'exécution ; si absentes, aucun effet n'est appliqué.

## Dashboard
Python 3.10+ ; depuis la racine :
```powershell
python dashboard/server.py --snapshot "CHEMIN_VERS_FactoryGame/Saved/FactoryCrisis/status.json"
```
Le chemin absolu est également affiché dans le journal Unreal sous FactoryCrisis. Ouvrir http://127.0.0.1:8765 et entrer utilisateur admin et mot de passe aléatoire affiché au terminal. Le serveur écoute seulement sur localhost. Pour un serveur distant, tunnel SSH recommandé. Ne pas exposer directement sur Internet.
Pour essayer l'interface sans jeu : python dashboard/server.py --demo
Les données de démonstration sont explicitement étiquetées. 
Tests : python -m unittest discover -s dashboard -p "test_*.py"
Aucune compilation Unreal ni exécution en jeu n'est attestée par cette alpha.

## Nouveautés 0.2
- Carte des machines (coordonnées réelles exportées, sans carte du monde) et courbes locales d'usure/incidents.
- Pour activer les commandes locales et la persistance, ajouter au lancement du jeu ou du serveur :
  `-FactoryCrisisWebControls -FactoryCrisisProfile=MaPartie`
  Choisir un profil différent pour chaque sauvegarde ; lettres ASCII, chiffres, tiret et underscore uniquement. Le stockage est externe à la sauvegarde ; restaurer une ancienne sauvegarde ne restaure pas l'usure correspondante. L'identité des acteurs doit être validée en jeu.
- Réparer remet l'usure à zéro et termine l'incident, sans coût. Pause et reprise nécessitent également le drapeau expérimental des effets réels. Pause limitée à 120 secondes ; reprise uniquement pour une pause attribuée au mod.
- Déclencher un incident relance le délai de 15 min. Les commandes ne sont pas actives en démonstration. Le serveur Python transmet une requête à la fois, avec expiration et identifiant de session. La confirmation réelle provient du jeu. Garder le dossier Saved accessible uniquement à l'utilisateur du serveur.
- Les graphiques ne représentent pas encore les unités produites/min ni les MW ; pas de données inventées.

Installation des sources dans le Starter Project sous Windows : `powershell -ExecutionPolicy Bypass -File tools/install-source.ps1 -StarterProject F:\SML` (adapter le chemin). Aucun moteur n'est téléchargé automatiquement.

## Distribution officielle Satisfactory Mod Manager
Le ZIP de sources GitHub n'est PAS un mod installable. Le paquet natif doit être produit par Alpakit Release à partir du Starter Project v3.12.1, avec les cibles Windows, Windows Server, Linux Server. Tester chaque cible avant de déclarer sa compatibilité. Le module est serveur/hôte uniquement (RequiredOnRemote=false), choix à valider en multijoueur.
- Starter Project : https://github.com/satisfactorymodding/SatisfactoryModLoader/tree/v3.12.1
- Guide de compilation : https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/ReleaseMod.html
- Publication : https://docs.ficsit.app/satisfactory-modding/latest/UploadToSMR.html
- Compte ficsit.app : créer une fiche avec la référence FactoryCrisis, puis envoyer le ZIP multi-cible d'Alpakit via New Version. Déclarer le recours à l'IA et le dashboard local (programme séparé, pas de connexion externe par défaut). Ne pas déclarer Works avant test réel.
- Vérification structurelle locale : python tools/check-release.py chemin/FactoryCrisis.zip
Le dashboard Python reste séparé du mod SML. Aucun binaire n'a encore été compilé, aucun paquet n'a été soumis à SMR.
