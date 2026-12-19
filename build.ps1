param([string]$Sdk="$HOME\Documents\nxdk", [string]$LLVM="C:\llvm\bin", [switch]$HostTest)
$ErrorActionPreference="Stop"
function Invoke-Checked($tool, [string[]]$options) {
    & $tool @options
    if ($LASTEXITCODE) { throw "$tool failed ($LASTEXITCODE)" }
}
Push-Location $PSScriptRoot
try {
    $lib="$Sdk\lib"
    $rnc="vendor\corsixth\rnc"
    $lua="vendor\lua-5.4.8\src"
    if (!(Test-Path '..\game_files\LEVELS\LEVEL.L12')) {
        throw "Build 15 requires all 12 levels. Check the game_files folder beside the repository. See README.md."
    }
    $units=@(Get-ChildItem "$lua\*.c" -Exclude lua.c,luac.c,linit.c,loadlib.c,liolib.c,loslib.c,ldblib.c | ForEach-Object BaseName)
    New-Item -Force -ItemType Directory build,build\disc | Out-Null
    foreach ($name in @("QDATA\TITLE01V.DAT","QDATA\TITLE01V.PAL","DATA\MPALETTE.DAT","DATA\VBLK-0.DAT","DATA\VBLK-0.TAB") + (1..12 | ForEach-Object {"LEVELS\LEVEL.L$_"})) {
        Copy-Item "..\game_files\$name" build\disc -Force
    }
    foreach ($script in 'strict','class','date','reputation','endconditions') {
        Copy-Item "vendor\corsixth\lua\$script.lua" build\disc -Force
    }
    Copy-Item LICENSE build\disc\XBOX-LICENSE.txt -Force
    Copy-Item vendor\corsixth\LICENSE.txt build\disc\CTH-LICENSE.txt -Force
    Copy-Item RNC-LICENSE.txt build\disc -Force
    Copy-Item clock.lua,freebuild.lua,LUA-LICENSE.txt build\disc -Force
    Invoke-Checked "g++.exe" @("-std=c++17","-O2","-I$rnc","pack_people.cpp","$rnc\rnc.cpp","-o","build\pack.exe")
    Invoke-Checked ".\build\pack.exe" @()
    # CorsixTH th_sound.cpp archive directory. Keep the CD archive off the Xbox heap.
    $archive=[IO.File]::ReadAllBytes((Resolve-Path '..\game_files\SOUND\DATA\SOUND-0.DAT'))
    $header=[BitConverter]::ToUInt32($archive,$archive.Length-4)
    $table=[BitConverter]::ToUInt32($archive,$header+50)
    $sounds=@{17='DOOROPE3.WAV';18='DOORCLO2.WAV';19='OCABSHRT.WAV';20='CCABSHRT.WAV';22='SQUEAK1.WAV';9='TYPING.WAV';7='PLAC_ST2.WAV';70='PLACE_R.WAV';25='SCRATCH.WAV';31='SIT.WAV';32='GETUP.WAV';21='SCLICK.WAV';26='POUR.WAV';27='PHCABO.WAV';28='PHCABCL.WAV';29='PHTAP.WAV';33='SWALLOW.WAV';51='POP.WAV';55='GETHEAD.WAV';56='HEADFILL.WAV';38='COINSLT2.WAV';39='CANDROP.WAV'}
    foreach ($index in $sounds.Keys) {
        $entry=$table+32*$index
        $name=[Text.Encoding]::ASCII.GetString($archive,$entry,16).Split([char]0)[0]
        if ($name -ne $sounds[$index]) { throw "Unexpected sound at index $index" }
        $offset=[BitConverter]::ToUInt32($archive,$entry+18)
        $length=[BitConverter]::ToUInt32($archive,$entry+26)
        if ($offset+$length -gt $archive.Length -or $length -gt 65536) { throw 'Invalid sound length' }
        [IO.File]::WriteAllBytes("$PSScriptRoot\build\disc\$name",$archive[$offset..($offset+$length-1)])
    }
    if ($HostTest) {
        New-Item -Force -ItemType Directory build\host | Out-Null
        Push-Location build\host
        try {
            Invoke-Checked "gcc.exe" (@("-O2","-DLUA_USE_C89","-c") + @($units | ForEach-Object {"..\..\$lua\$_.c"}))
        } finally { Pop-Location }
        Invoke-Checked "g++.exe" (@("-std=c++17","-O2","-Wall","-Wextra","-DLUA_USE_C89","-I$lua","-I$rnc","-IC:/msys64/ucrt64/include/SDL2","viewer.cpp","$rnc\rnc.cpp","-lSDL2","-o","build\test.exe") + @($units | ForEach-Object {"build\host\$_.o"}))
        Invoke-Checked ".\build\test.exe" @()
    }
    # Use the installed nxdk-cxx and nxdk-link settings with native Windows tools.
    $flags=@("-target","i386-pc-win32","-march=pentium3","-ffreestanding","-nostdlib","-fno-builtin",
        "-I$lib\libcxx\include","-I$lib","-I$lib\xboxrt\libc_extensions","-isystem","$lib\pdclib\include",
        "-I$lib\pdclib\platform\xbox\include","-I$lib\winapi","-I$lib\xboxrt\vcruntime","-I$lib\sdl\SDL2\include",
        "-I$rnc","-Wno-builtin-macro-redefined","-D__STDC__=1","-DNXDK","-DXBOX","-U__STDC_NO_THREADS__","-fno-exceptions","-std=c++17","-O2","-c")
    $flags+=@("-DLUA_USE_C89","-I$lua")
    $cflags=@($flags | Where-Object {$_ -notmatch 'libcxx|std=c\+\+|fno-exceptions|^-Ivendor'})
    New-Item -Force -ItemType Directory build\lua | Out-Null
    Push-Location build\lua
    try {
        Invoke-Checked "$LLVM\clang.exe" ($cflags + @("-std=c11","-include","..\..\lua_config.h") + @($units | ForEach-Object {"..\..\$lua\$_.c"}))
    } finally { Pop-Location }
    Invoke-Checked "$LLVM\clang.exe" ($flags + @("$rnc\rnc.cpp","-o","build\rnc.obj"))
    Invoke-Checked "$LLVM\clang.exe" ($flags + @("viewer.cpp","-o","build\viewer.obj"))
    # Override the archive's audio.obj locally without modifying NXDK.
    Invoke-Checked "$LLVM\clang.exe" ($cflags + @("-std=c11","-O0","-include","audio_alignment.h","$lib\hal\audio.c","-o","build\audio.obj"))
    Invoke-Checked "$LLVM\lld-link.exe" (@("-subsystem:windows","-fixed","-base:0x00010000","-stack:262144",
        "-merge:.edata=.edataxb","-include:_automount_d_drive","-out:build\main.exe","-map:build\main.map","build\audio.obj","build\viewer.obj","build\rnc.obj",
        "-libpath:$lib","libnxdk.lib","libnxdk_automount_d.lib","libnxdk_hal.lib","libpdclib.lib","libwinapi.lib",
        "libxboxrt.lib","libSDL2.lib","nxdk_usb.lib","libpbkit.lib","winmm.lib","$lib\xboxkrnl\libxboxkrnl.lib") + @($units | ForEach-Object {"build\lua\$_.o"}))
    $symbol = Select-String -Path build\main.map -Pattern '\s_ac97Device\s+([0-9a-fA-F]+)\s'
    if (!$symbol -or $symbol.Count -ne 1) { throw "Missing or ambiguous AC97 device symbol" }
    $address = [Convert]::ToUInt32($symbol.Matches[0].Groups[1].Value,16)
    if ($address % 4096) { throw "AC97 descriptor table must be page aligned" }
    Write-Output ("AC97 descriptor table verified at 0x{0:X8}" -f $address)
    Invoke-Checked "$Sdk\tools\cxbe\cxbe.exe" @("-OUT:build\disc\default.xbe","-TITLE:CorsixTH Free Build 15d","build\main.exe")
    New-Item -Force -ItemType Directory build\update15 | Out-Null
    Copy-Item build\disc\default.xbe,build\disc\OFFICE.BIN,build\disc\COINSLT2.WAV,build\disc\CANDROP.WAV build\update15 -Force
    New-Item -Force -ItemType Directory build\update15d | Out-Null
    Copy-Item build\disc\default.xbe,build\disc\OFFICE.BIN build\update15d -Force
    Invoke-Checked "$Sdk\tools\extract-xiso\build\extract-xiso.exe" @("-c","build\disc","$PSScriptRoot\build\CorsixTH.iso")
} finally { Pop-Location }
