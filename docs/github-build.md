# Compilation native 100 % GitHub Actions (préparée, non validée)

Aucun PC personnel n'est utilisé pour le workflow natif. Il cible un runner Linux x64 hébergé par GitHub de grande capacité (label paramétrable). GitHub Pro individuel ne donne pas accès à ces runners : une organisation Team ou Enterprise Cloud doit configurer le runner et donner accès au dépôt. Les minutes de ces runners sont facturables, même pour un dépôt public.

## Actions obligatoires du propriétaire (une fois)
1. Associer le compte GitHub à Epic Games : https://www.unrealengine.com/ue-on-github
2. Autoriser le dépôt Unreal CSS : https://linker.ficsit.app/link
3. Créer un jeton de lecture autorisé pour les releases privées CSS, puis créer les secrets du dépôt dans Settings > Secrets and variables > Actions : CSS_ENGINE_TOKEN, WWISE_EMAIL, WWISE_PASSWORD. Ne jamais mettre ces données dans les sources.
4. Configurer un runner GitHub hébergé Linux x64 de grande capacité depuis les paramètres de l'organisation. Choisir un label réel, suffisamment de RAM et de stockage (préflight exige 150 Go libres). Aucun runner n'est créé par ce dépôt. Documentation : https://docs.github.com/en/actions/how-tos/manage-runners/larger-runners/manage-larger-runners
5. Accepter les licences nécessaires (Unreal, Wwise, MSVC) avant compilation.

## Compiler
Actions > Build Factory Crisis (SML) > Run workflow.
Renseigner le label du runner, le tag CSS compatible (par défaut 5.6.1-css-87, accès et assets vérifiés avant le build), confirmer les licences et frais potentiels.
Le workflow installe les outils Linux, Wine et MSVC Wine sur la machine éphémère en reprenant les étapes officielles SML v3.12.1, télécharge Unreal CSS depuis le dépôt privé, intègre Wwise, compile et demande à Alpakit les cibles Windows et serveurs Windows/Linux.
Seuls les ZIP Alpakit du mod sont exportés en artifact, jamais les SDK. Les contrôles Python/JSON et la syntaxe Bash s'exécutent aussi sur push sur runner standard, sans lancer de runner payant.
Le ZIP FactoryCrisis-Alpakit n'apparaît qu'en cas de réussite. Il doit ensuite être testé en jeu et publié sur SMR par un compte autorisé.

## Références
- https://docs.ficsit.app/satisfactory-modding/latest/Development/Linux/LinuxCi.html
- https://github.com/satisfactorymodding/SatisfactoryModLoader/blob/v3.12.1/.github/workflows/build.yml
