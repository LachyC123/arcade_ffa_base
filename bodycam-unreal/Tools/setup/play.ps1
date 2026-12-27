# Runs the game alone, without the editor around it.   -Tour photographs the places in Import/data/tour.json into Saved/HaldenTour and stops   -Baked uses the light of the web game, for weak graphics cards
param([switch]$Tour, [switch]$Baked, [int]$Width = 1920, [int]$Height = 1080, [switch]$Window)
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path; $Project = Join-Path $Root 'HaldenWorks.uproject'; $Path = ''; $Note = Join-Path $Root 'Saved\engine.txt'; if (Test-Path $Note) { $Path = (Get-Content $Note -Raw).Trim() }
function Stop-Here([string]$Why) { Write-Host ''; Write-Host "  $Why" -ForegroundColor Yellow; Write-Host ''; Start-Sleep -Seconds 12; exit 1 }
if (-not $Path) { Stop-Here 'Run SETUP.bat first.' }
# One Unreal at a time: two of them fill the memory of a laptop, and then all of them stand still.
$Open = @(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" -ErrorAction SilentlyContinue)
if (@($Open | Where-Object { $_.CommandLine -like '*HaldenWorks.uproject*' }).Count) { Stop-Here 'The game is already open, still loading or still closing. Give it a minute. If it is stuck, restart the laptop.' }
if ($Open.Count) { Stop-Here 'Another Unreal project is open. Save and close it first, then start PLAY.bat again.' }
$Why = @(); $Free = (Get-PSDrive -Name $Root.Substring(0, 1)).Free / 1GB; if ($Free -lt 6) { $Why += ('Only {0:n1} GB is free on this disk and the game needs about 6 to run well. Free some space, or restart the laptop, which often frees some.' -f $Free) }
# The game takes a good 9 GB of memory. When other programs hold it all and the disk has no room for Windows to stretch it, the game stops in the middle of a round.
$Room = (Get-CimInstance Win32_OperatingSystem).FreeVirtualMemory / 1MB + [Math]::Max(0, $Free - 6); if ($Room -lt 10) { $Why += ('Other programs leave only {0:n1} GB of memory and the game needs about 10. Close Unity, Blender and other big programs.' -f $Room) }
if ($Why.Count) { Stop-Here ($Why -join ' ') }
$A = @("`"$Project`"", '-game', "-ResX=$Width", "-ResY=$Height"); if ($Window -or $Tour) { $A += '-windowed' } else { $A += '-fullscreen' }; if ($Tour) { $A += '-HaldenTour','-ForceRes' }; if ($Baked) { $A += '-HaldenBaked' }
$Game = Start-Process (Join-Path $Path 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $A -PassThru
# Loading takes a while and shows nothing at first, which looks as if nothing had happened.
Write-Host ''; Write-Host '  VANTA BODY 4 is loading. This takes about a minute, longer the first time.'; Write-Host '  This window closes by itself.'; Write-Host -NoNewline '  '
for ($i = 0; $i -lt 90; $i++) { Start-Sleep -Seconds 2; $Game.Refresh(); if ($Game.HasExited) { Stop-Here 'The game closed while loading. Tell Claude, the reason is in Saved\Logs\HaldenWorks.log.' }; if ($Game.MainWindowTitle -like 'HaldenWorks*') { break }; Write-Host -NoNewline '.' }
