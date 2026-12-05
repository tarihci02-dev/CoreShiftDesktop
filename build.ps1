$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
  windres app.rc -O coff -o app.res
  if ($LASTEXITCODE) {throw 'windres failed'}
  g++ desktop.cpp app.res -o CoreShiftDesktop.exe -std=c++17 -Os -s -municode -mwindows -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections "-Wl,--gc-sections" -static-libgcc -static-libstdc++ -Wall -Wextra -Wno-missing-field-initializers -lgdi32 -ldwmapi -lshell32 -lole32 -loleaut32 -luuid -ladvapi32
  if ($LASTEXITCODE) {throw 'Native build failed'}
} finally { Pop-Location }


