# Builds TimeExplorer.exe and TimeExplorerCLI.exe with Microsoft's Visual C++ (cl.exe is called directly; vcvars64.bat can stall on a busy PC)
$ErrorActionPreference = 'Stop'; Set-Location $PSScriptRoot
$ms = (Get-ChildItem "C:\Program Files*\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*" -Directory | Sort-Object Name | Select-Object -Last 1).FullName
$kit = "C:\Program Files (x86)\Windows Kits\10"; $v = (Get-ChildItem "$kit\Include" -Directory | Where-Object { Test-Path "$($_.FullName)\um\windows.h" } | Sort-Object Name | Select-Object -Last 1).Name
$env:INCLUDE = "$ms\include;$kit\Include\$v\ucrt;$kit\Include\$v\um;$kit\Include\$v\shared;$kit\Include\$v\winrt"; $env:LIB = "$ms\lib\x64;$kit\Lib\$v\ucrt\x64;$kit\Lib\$v\um\x64"
$bin = "$ms\bin\Hostx64\x64"; $env:PATH = "$bin;$kit\bin\$v\x64;$env:PATH"
function Invoke-Step { param($exe, $a) & $exe @a; if ($LASTEXITCODE) { throw "$exe failed" } }
Invoke-Step 'rc.exe' @('/nologo', '/fo', 'TimeExplorer.res', 'TimeExplorer.rc')
$common = @('/nologo', '/O2', '/EHsc', '/std:c++17', '/utf-8', '/W3', '/MT', '/D_CRT_SECURE_NO_WARNINGS')
Invoke-Step 'cl.exe' ($common + @('/D_UNICODE', '/DUNICODE', '/Fe:TimeExplorer.exe', 'TimeExplorerGUI.cpp', 'TimeExplorer.res', 'user32.lib', 'gdi32.lib', 'gdiplus.lib', 'comctl32.lib', 'comdlg32.lib', 'ole32.lib', 'shell32.lib', '/link', '/SUBSYSTEM:WINDOWS', '/MANIFEST:NO'))
Invoke-Step 'cl.exe' ($common + @('/Fe:TimeExplorerCLI.exe', 'TimeExplorer.cpp'))
Remove-Item *.obj, TimeExplorer.res
Write-Output "built with MSVC $(Split-Path $ms -Leaf), Windows kit $v"
