# Factory Crisis — alpha 0.1.0
Mod Satisfactory en développement. Configuration : difficulté hard, événement toutes les 15 minutes de jeu, usure activée, aucune destruction permanente, supervision Web, logique serveur autoritaire.

## Contenu
- Module natif Unreal : détection des fabricants, usure, sélection aléatoire pondérée de pannes/surchauffes/incidents électriques, récupération après durée limitée, export JSON toutes les 5 secondes.
- Dashboard local authentifié : machines, usure, événement actif, historique récent, état de connexion.
- Les effets réels sur les machines sont expérimentaux et désactivés par défaut (voir ci-dessous). Sans effets, les incidents sont simulés sur les machines détectées. Les trois types d'incident utilisent pour le moment le même effet de pause. Aucune destruction, aucun changement de stock.
- Exécution uniquement sur l'hôte/serveur, pas de duplication côté client. La compatibilité multijoueur reste à tester. Pas de sauvegarde d'usure entre sessions dans cette alpha.
- Pas encore de production/min, puissance, interface en jeu, réparations manuelles, convoyeurs, météorites ou bonus réels.

## Compiler le mod
1. Installer le Starter Project et Unreal Engine CSS correspondant exactement à votre version du jeu/SML : https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/index.html
2. Copier Mods/FactoryCrisis dans le dossier Mods du Starter Project. Adapter GameVersion et SemVersion SML dans Alpakit à la version réellement installée.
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
