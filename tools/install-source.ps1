param([Parameter(Mandatory=$true)][string]$StarterProject)
$ErrorActionPreference='Stop'
$project=Join-Path $StarterProject 'FactoryGame.uproject'
if(!(Test-Path -LiteralPath $project)){throw 'FactoryGame.uproject introuvable : installer le Starter Project SML.'}
$src=Join-Path $PSScriptRoot '../Mods/FactoryCrisis'
$dest=Join-Path $StarterProject 'Mods/FactoryCrisis'
if(Test-Path -LiteralPath $dest){throw "Le dossier existe déjà : sauvegardez-le et retirez-le avant de copier."}
New-Item -ItemType Directory -Path (Join-Path $StarterProject 'Mods') -Force | Out-Null
Copy-Item -LiteralPath $src -Destination $dest -Recurse
Write-Host 'Source copiée. Ouvrir FactoryGame.uproject avec Unreal CSS, puis compiler et utiliser Alpakit Dev.'
