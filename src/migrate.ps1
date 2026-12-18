# Foobar Enhancements: moves an installed foobar2000's profile into this portable copy.
# Run by the component after foobar2000 closes. Args: pid oldProfile newProfile exe uninstallExe(or "none")
param($fbPid, $old, $new, $exe, $uninst)
$ErrorActionPreference = 'Continue'
$log = Join-Path $new 'migration-log.txt'
function Log($m) { Add-Content -Path $log -Value ("{0}  {1}" -f (Get-Date -Format s), $m) }
try { Wait-Process -Id $fbPid -Timeout 60 -ErrorAction SilentlyContinue } catch {}
Start-Sleep -Milliseconds 500
Log "Transfer from $old"

# Keep what the portable had, just in case.
$bk = Join-Path (Split-Path $new) ("profile-before-transfer-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
robocopy $new $bk /E /XD user-components-x64 user-components /NFL /NDL /NJH /NJS | Out-Null
Log "Portable's previous profile saved to $bk"

# Copy everything except components and foo_youtube's downloader (the portable has its own, with Deno).
robocopy $old $new /E /XD user-components-x64 user-components managed /XF migration-log.txt /NFL /NDL /NJH /NJS | Out-Null
Log "Copied profile (robocopy exit $LASTEXITCODE). The old profile was left as it was."

# Register this copy as an audio player for the current user.
$q = '"' + $exe + '"'
$prog = 'foobar2000.Portable.Audio'
$c = "HKCU:\Software\Classes\$prog"
New-Item "$c\shell\open\command" -Force | Out-Null
Set-ItemProperty $c '(default)' 'Audio file (foobar2000)'
New-Item "$c\DefaultIcon" -Force | Out-Null
Set-ItemProperty "$c\DefaultIcon" '(default)' "$exe,0"
Set-ItemProperty "$c\shell\open\command" '(default)' "$q `"%1`""
New-Item "$c\shell\enqueue\command" -Force | Out-Null
Set-ItemProperty "$c\shell\enqueue" '(default)' 'Add to foobar2000 playlist'
Set-ItemProperty "$c\shell\enqueue\command" '(default)' "$q /add `"%1`""
$cap = 'HKCU:\Software\foobar2000 Portable\Capabilities'
New-Item "$cap\FileAssociations" -Force | Out-Null
Set-ItemProperty $cap ApplicationName 'foobar2000'
Set-ItemProperty $cap ApplicationDescription 'foobar2000 audio player'
foreach ($e in 'mp3','flac','m4a','aac','ogg','opus','wav','wma','wv','ape','mka','mpc','tak','tta','m3u','m3u8','pls','cue','fpl') {
	Set-ItemProperty "$cap\FileAssociations" ".$e" $prog
	New-Item "HKCU:\Software\Classes\.$e\OpenWithProgids" -Force | Out-Null
	New-ItemProperty "HKCU:\Software\Classes\.$e\OpenWithProgids" $prog -Value ([byte[]]@()) -PropertyType Binary -Force | Out-Null
}
New-Item 'HKCU:\Software\RegisteredApplications' -Force -ErrorAction SilentlyContinue | Out-Null
Set-ItemProperty 'HKCU:\Software\RegisteredApplications' 'foobar2000' 'Software\foobar2000 Portable\Capabilities'
Log "Registered $exe as an audio player"

# Shortcuts.
$sh = New-Object -ComObject WScript.Shell
foreach ($p in "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\foobar2000.lnk", "$env:USERPROFILE\Desktop\foobar2000.lnk") {
	$l = $sh.CreateShortcut($p); $l.TargetPath = $exe; $l.WorkingDirectory = (Split-Path $exe); $l.Save()
}
Log "Start menu and desktop shortcuts point here"

# Uninstall the old installed copy (needs admin; the user may decline the prompt).
if ($uninst -ne 'none' -and (Test-Path $uninst)) {
	try { Start-Process $uninst -ArgumentList '/S' -Verb RunAs -Wait -ErrorAction Stop; Log "Old foobar2000 uninstalled" }
	catch { Log "Old foobar2000 was not uninstalled: $_" }
}

Start-Process $exe
Start-Sleep 2
Start-Process 'ms-settings:defaultapps'
Log "Done"
