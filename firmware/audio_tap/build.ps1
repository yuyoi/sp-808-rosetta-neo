# Build, and with -Port COMx also flash over USB, or with -Wifi sp808.local over Wi-Fi. Example: .\build.ps1 -Port COM7
param([string]$Port = "", [string]$Wifi = "")
$env:PATH += ";C:\Windows\System32\WindowsPowerShell\v1.0"
$fqbn = "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=custom,CDCOnBoot=cdc"
$out = Join-Path $PSScriptRoot "..\build_audio"
arduino-cli compile -b $fqbn --warnings default --library (Join-Path $PSScriptRoot "..\RosettaNet") --build-property upload.maximum_size=4194304 --output-dir $out $PSScriptRoot
if ($LASTEXITCODE) { exit 1 }
if ($Port) { arduino-cli upload -b $fqbn -p $Port --input-dir $out $PSScriptRoot }
if ($Wifi) { curl.exe -sS --fail-with-body -H "X-Rosetta: 1" -F "f=@$out\audio_tap.ino.bin" "http://$Wifi/update"; if ($LASTEXITCODE) { exit 1 } }
