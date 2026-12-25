# Sets the project up on this computer: finds Unreal and Visual Studio, fetches the free textures, builds the code, fills the editor project, opens it.
# Started by SETUP.bat. Safe to run again: what is done already is skipped.   -Engine <folder>  -Redo  -NoOpen
param([string]$Engine = '', [switch]$Redo, [switch]$NoOpen, [string]$Surfaces = '4k', [string]$Props = '2k')
$ErrorActionPreference = 'Stop'; $Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path; $Project = Join-Path $Root 'HaldenWorks.uproject'; $Saved = Join-Path $Root 'Saved'; New-Item -ItemType Directory -Force $Saved | Out-Null
function Step($t) { Write-Host ''; Write-Host "== $t" -ForegroundColor Cyan }
function Stop-Here($t) { Write-Host ''; Write-Host $t -ForegroundColor Yellow; exit 1 }

if (Get-Process -Name 'UnrealEditor*' -ErrorAction SilentlyContinue) { Stop-Here 'Unreal is open. Save your work, close every Unreal window (other projects too) and run SETUP again: two at once can use up the memory, and the code cannot be built meanwhile.' }

Step 'Looking for Unreal Engine 5'
$Found = @()
if ($Engine) { $Found += [pscustomobject]@{ Version = [version]'99.0'; Path = $Engine; Id = '' } }
else {
	$List = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
	if (Test-Path $List) { foreach ($I in (Get-Content $List -Raw | ConvertFrom-Json).InstallationList) { if ($I.AppName -match '^UE_(5\.\d+)$') { $Found += [pscustomobject]@{ Version = [version]$Matches[1]; Path = $I.InstallLocation; Id = $Matches[1] } } } }
	foreach ($K in (Get-ChildItem 'HKLM:\SOFTWARE\EpicGames\Unreal Engine' -ErrorAction SilentlyContinue)) { $D = (Get-ItemProperty $K.PSPath).InstalledDirectory; if ($D -and $K.PSChildName -match '^5\.\d+$') { $Found += [pscustomobject]@{ Version = [version]$K.PSChildName; Path = $D; Id = $K.PSChildName } } }
}
if (-not $Engine) { # also unpacked by hand, outside the launcher
	foreach ($Base in @($env:USERPROFILE, 'C:\', 'D:\', 'C:\Epic Games', 'D:\Epic Games', $env:ProgramFiles)) { if ($Base -and (Test-Path $Base)) { foreach ($D in (Get-ChildItem -Path (Join-Path $Base 'UE_5.*') -ErrorAction SilentlyContinue)) { if ($D.Name -match '^UE_(5\.\d+)$') { $Found += [pscustomobject]@{ Version = [version]$Matches[1]; Path = $D.FullName; Id = $Matches[1] } } } } }
}
$Found = @($Found | Where-Object { Test-Path (Join-Path $_.Path 'Engine\Build\BatchFiles\Build.bat') } | Sort-Object Version -Descending)
if (-not $Found.Count) { Stop-Here 'No Unreal Engine 5 was found. Install one in the Epic Games Launcher (Unreal Engine > Library > +), then run SETUP again.' }
$UE = $Found[0]; Write-Host "Using $($UE.Path)"; [IO.File]::WriteAllText((Join-Path $Saved 'engine.txt'), $UE.Path)
if ($UE.Version -lt [version]'5.4') { Write-Host 'This project was written for 5.4 or newer (checked against 5.6). An older one may not build.' -ForegroundColor Yellow }
if ($UE.Id) { $J = Get-Content $Project -Raw; $N = $J -replace '"EngineAssociation": "[^"]*"', ('"EngineAssociation": "' + $UE.Id + '"'); if ($N -ne $J) { [IO.File]::WriteAllText($Project, $N) } }

Step 'Looking for the C++ tools of Visual Studio'
$Where = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'; $VS = ''
if (Test-Path $Where) { $VS = & $Where -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath }
if (-not $VS) { Stop-Here 'Visual Studio is missing its C++ tools. Open "Visual Studio Installer", press Modify, tick "Desktop development with C++" and "Game development with C++", press Modify again, then run SETUP again.' }
Write-Host "Using $VS"
$Free = [math]::Round((Get-Item $Root).PSDrive.Free / 1GB); if ($Free -lt 25) { Write-Host "Only $Free GB free on this drive; 25 GB is comfortable." -ForegroundColor Yellow }

Step 'Fetching the free textures (about 1.4 GB the first time)'
$Py = Join-Path $UE.Path 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe'
& $Py (Join-Path $PSScriptRoot 'fetch.py') --surfaces $Surfaces --props $Props; if ($LASTEXITCODE) { Stop-Here 'The download did not finish. Check the internet connection and run SETUP again; it carries on where it stopped.' }

$Rubble = Join-Path $Root 'Import\level\Rubble.fbx'
if ($Redo -or -not (Test-Path $Rubble)) { # the broken concrete and brick; without Blender the plain blocks of the web game stay
	Step 'Breaking the debris in Blender (a few minutes, once)'
	$Blender = @(Get-ChildItem -Path (Join-Path $env:ProgramFiles 'Blender Foundation\Blender *\blender.exe') -ErrorAction SilentlyContinue | Sort-Object { [version]($_.Directory.Name -replace '[^0-9.]', '') } -Descending)
	if ($Blender.Count) { $ErrorActionPreference = 'Continue'; & $Blender[0].FullName -b --factory-startup -P (Join-Path $Root 'Tools\export\rubble.py') | Select-String -Pattern '^RUBBLE' | ForEach-Object { Write-Host $_.Line }; $ErrorActionPreference = 'Stop'; if (-not (Test-Path $Rubble)) { Write-Host 'That did not work; the plain debris stays.' -ForegroundColor Yellow } }
	else { Write-Host 'Blender is not installed, so the plain debris stays. It is free at blender.org; run SETUP again afterwards.' -ForegroundColor Yellow }
}

Step 'Building the game code (a few minutes)'
$BuildLog = Join-Path $Saved 'halden_build.txt'; $ErrorActionPreference = 'Continue' # the old PowerShell of Windows stops at the first warning a tool prints otherwise
& (Join-Path $UE.Path 'Engine\Build\BatchFiles\Build.bat') HaldenWorksEditor Win64 Development "-Project=$Project" -WaitMutex 2>&1 | Tee-Object -FilePath $BuildLog
if ($LASTEXITCODE) { Write-Host ''; Select-String -Path $BuildLog -Pattern 'error' | Select-Object -First 15 | ForEach-Object { Write-Host $_.Line -ForegroundColor Red }; Stop-Here "The code did not build. The whole story is in $BuildLog" }

Step 'Filling the project: textures, materials, building, props, lights (10 to 40 minutes the first time, the window stays busy)'
$env:UE_PYTHONPATH = $PSScriptRoot; $env:HALDEN_REDO = $(if ($Redo) { '1' } else { '0' }); $Report = Join-Path $Saved 'halden_setup.txt'; if (Test-Path $Report) { Remove-Item $Report }
& (Join-Path $UE.Path 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') $Project '-ExecutePythonScript=setup_halden.py' -unattended -RenderOffscreen -nosplash -nopause -stdout -FullStdOutLogOutput | Select-String -Pattern '\[Halden\]|Failed to compile Material|Fatal error' | ForEach-Object { Write-Host ($_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '') }
if (-not (Test-Path $Report) -or -not (Select-String -Path $Report -Pattern 'FINISHED' -Quiet)) { Stop-Here "The editor stopped before the end. See $Report and $(Join-Path $Saved 'Logs\HaldenWorks.log')" }
Write-Host (Get-Content $Report -Tail 1) -ForegroundColor Green
if (-not $NoOpen) { Step 'Opening the project. Press Play at the top (or run PLAY.bat for the game alone).'; Start-Process (Join-Path $UE.Path 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList "`"$Project`"" }
