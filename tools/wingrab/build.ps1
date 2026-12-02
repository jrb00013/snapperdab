$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $csc /nologo /optimize+ /out:WinGrab.exe /reference:System.Drawing.dll WinGrab.cs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Output "built $PWD\WinGrab.exe"
