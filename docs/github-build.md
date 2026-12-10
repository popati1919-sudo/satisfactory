# Compilation native sur GitHub Actions

Le workflow manuel Build Factory Crisis (SML) télécharge SML v3.12.1,
prépare Unreal CSS depuis le dépôt privé officiel, intègre Wwise, compile
et exporte les ZIP Alpakit pour les trois cibles. Il ne publie aucun SDK
propriétaire. Il n'a pas encore été exécuté avec un environnement complet.

## Prérequis obligatoires

- Lier GitHub à Epic Games : https://www.unrealengine.com/ue-on-github
- Lier GitHub au dépôt CSS : https://linker.ficsit.app/link
- Runner Linux x64 auto-hébergé dédié, étiqueté factory-crisis,
  suffisamment de stockage/RAM, outils git, gh, zstd, Python, Wine et MSVC Wine
  configurés suivant la CI officielle SML. Ne pas exécuter de PR non fiables
  sur ce runner. Utiliser un runner isolé et réservé à ce dépôt.
- Compte Wwise et accès SDK 2025.1.6.9117.
- Settings > Secrets and variables > Actions :
  CSS_ENGINE_TOKEN (jeton lecture seule autorisé sur le dépôt privé CSS),
  WWISE_EMAIL, WWISE_PASSWORD. Ne jamais partager de jeton dans un message.
- Variables : UE_WINE_MSVC (chemin absolu de l'outil MSVC Wine préparé),
  facultativement CSS_ENGINE_ROOT si Unreal CSS est déjà installé.
  Le workflow ne peut pas installer Wine/MSVC sur un runner inexistant.

## Démarrage
Actions > Build Factory Crisis (SML) > Run workflow.
Laisser le tag CSS 5.6.1-css-87 si les assets correspondants existent ;
sinon choisir un tag compatible confirmé dans les releases privées.
L'artefact FactoryCrisis-Alpakit apparaît uniquement si compilation réussie.
Les ZIP produits par Alpakit doivent être testés en jeu avant publication SMR.

Référence officielle : https://docs.ficsit.app/satisfactory-modding/latest/Development/Linux/LinuxCi.html
CI de référence : https://github.com/satisfactorymodding/SatisfactoryModLoader/blob/v3.12.1/.github/workflows/build.yml
