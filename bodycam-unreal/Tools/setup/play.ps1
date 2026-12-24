# Runs the game alone, without the editor around it.   -Tour photographs the places in Import/data/tour.json into Saved/HaldenTour and stops   -Baked uses the light of the web game, for weak graphics cards
param([switch]$Tour, [switch]$Baked, [int]$Width = 1920, [int]$Height = 1080, [switch]$Window)
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path; $Project = Join-Path $Root 'HaldenWorks.uproject'; $Id = (Get-Content $Project -Raw | ConvertFrom-Json).EngineAssociation; $Path = ''
$List = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'; if (Test-Path $List) { $Path = ((Get-Content $List -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq "UE_$Id" } | Select-Object -First 1).InstallLocation }
if (-not $Path) { Write-Host 'Run SETUP.bat first.'; exit 1 }
$A = @("`"$Project`"", '-game', "-ResX=$Width", "-ResY=$Height", '-log'); if ($Window -or $Tour) { $A += '-windowed' } else { $A += '-fullscreen' }; if ($Tour) { $A += '-HaldenTour' }; if ($Baked) { $A += '-HaldenBaked' }
Start-Process (Join-Path $Path 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $A
