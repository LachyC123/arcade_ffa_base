# Puts the motion captured soldiers that come with Unreal onto ours. Run once, from the project folder, with every Unreal closed:
#   powershell -ExecutionPolicy Bypass -File Tools\moves\moves.ps1 [-Engine C:\path\to\UE_5.8]
# Works in a little project of its own under Saved\Moves; the game itself only gets Import\data\moves.hwb. Without that file it plays as before.
param([string]$Engine = "$env:USERPROFILE\UE_5.8")
$ErrorActionPreference = 'Stop'; $root = (Resolve-Path "$PSScriptRoot\..\..").Path; $out = Join-Path $root 'Saved\Moves'; $from = Join-Path $Engine 'Templates\TemplateResources\High\Characters\Content\Mannequins'; $to = Join-Path $out 'Content\Characters\Mannequins'
if (-not (Test-Path $from)) { throw "No animations in $from" }
New-Item -ItemType Directory -Force "$to\Meshes" | Out-Null; Copy-Item "$from\Anims" $to -Recurse -Force; Copy-Item "$from\Meshes\SK_Mannequin.uasset" "$to\Meshes" -Force
[IO.File]::WriteAllText("$out\Moves.uproject", '{"FileVersion":3,"EngineAssociation":"","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true},{"Name":"MoverExamples","Enabled":true}]}')
$env:HALDEN_MOVES = $out; $env:UE_PYTHONPATH = "$PSScriptRoot"
& "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$out\Moves.uproject" "-ExecutePythonScript=$PSScriptRoot\take.py" -unattended -nullrhi -nosplash -nopause -nosound | Out-File "$out\editor.txt"
Get-Content "$out\take.txt" -Tail 3
$py = Join-Path $Engine 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe'; & $py -I "$PSScriptRoot\make.py" "$out\raw.json" "$root\Import\data\people.hwb" "$root\Import\data\moves.hwb"
