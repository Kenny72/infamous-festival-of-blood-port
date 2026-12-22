# build_vk_window_test.ps1 - build tools\vk_window_test.c (a magenta Vulkan window: is windowed Vulkan shown on this
# PC at all?) into work\bin\vk_window_test.exe with the portable toolchain (tools-cache) and deps\ (SDL3, Vulkan-Headers).
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$t = Join-Path $root "tools-cache"
$v = (Get-ChildItem (Join-Path $t "msvc\VC\Tools\MSVC") | Select-Object -First 1).Name
$s = (Get-ChildItem (Join-Path $t "sdk\Include") | Where-Object { $_.Name -like "10.*" } | Select-Object -Last 1).Name
$msvc = Join-Path $t "msvc\VC\Tools\MSVC\$v"; $inc = Join-Path $t "sdk\Include\$s"; $lib = Join-Path $t "sdk\Lib\$s"
$sdl = Get-ChildItem (Join-Path $root "deps") -Directory -Filter "SDL3-*" | Select-Object -First 1 -ExpandProperty FullName
$bin = Join-Path $root "work\bin"
New-Item -ItemType Directory -Force $bin | Out-Null
& (Join-Path $t "llvm\bin\clang-cl.exe") /nologo /O2 /W3 `
    -imsvc "$msvc\include" -imsvc "$inc\ucrt" -imsvc "$inc\um" -imsvc "$inc\shared" `
    -I "$sdl\include" -I (Join-Path $root "deps\Vulkan-Headers\include") `
    (Join-Path $PSScriptRoot "vk_window_test.c") "/Fe$bin\vk_window_test.exe" "/Fo$bin\vk_window_test.obj" -fuse-ld=lld `
    /link "/LIBPATH:$msvc\lib\x64" "/LIBPATH:$lib\ucrt\x64" "/LIBPATH:$lib\um\x64" "$sdl\lib\x64\SDL3.lib" /SUBSYSTEM:CONSOLE
if ($LASTEXITCODE) { throw "vk_window_test build failed" }
Copy-Item "$sdl\lib\x64\SDL3.dll" $bin -Force
"$bin\vk_window_test.exe"
