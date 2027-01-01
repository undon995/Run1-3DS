# Packages the CIA on Windows. usage: make_cia.ps1 -Bannertool path -Makerom path
param($Bannertool,$Makerom)
Set-Location (Split-Path $PSScriptRoot)
New-Item -ItemType Directory -Force cia_build | Out-Null
& $Bannertool makesmdh -s 'Run 1 3DS' -l 'Run Classic 1.0' -p 'Homebrew Port' -i assets/icon.png -o cia_build/icon.icn
& $Bannertool makebanner -i assets/banner.png -a assets/banner.wav -o cia_build/banner.bnr
& $Makerom -f cia -major 1 -minor 0 -micro 0 -o Run1_2008_3DS.cia -target t -exefslogo -rsf project.rsf -elf Run1_2008_3DS.elf -icon cia_build/icon.icn -banner cia_build/banner.bnr
if($LASTEXITCODE){ throw 'makerom failed' }
Get-Item Run1_2008_3DS.cia,Run1_2008_3DS.3dsx | Format-Table Name,Length,LastWriteTime
