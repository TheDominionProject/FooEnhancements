# Foobar Enhancements: keeps YouTube playback working.
# Makes sure yt-dlp and Deno are there, current, and that yt-dlp knows about both
# JavaScript engines (Deno, and the QuickJS that comes with foo_youtube).
# Args: profileDir mode(auto|manual) qjsPath(or none) resultFile
param($profileDir, $mode, $qjs, $result)
$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$ua = @{ 'User-Agent' = 'FooEnhancements' }
$lines = New-Object System.Collections.Generic.List[string]
function Note($status, $name, $detail) { $lines.Add("$status|$name|$detail") }

# yt-dlp plugin: foo_youtube can't decode YouTube's newer HLS audio, so normal videos get direct formats only.
$fooenhPlugin = @'
# Foobar Enhancements: help foo_youtube play YouTube.
# 1. Ask the visionos client first. foo_youtube passes its own --extractor-args, which
#    replaces any player_client set in yt-dlp.conf, so this is set here instead.
#    Links from the TV client often fail with 403 in foo_youtube.
# 2. For normal videos, drop HLS formats when direct ones exist: foo_youtube's built-in
#    decoder can't read YouTube's newer HLS audio. Live streams keep HLS.
from yt_dlp.extractor.youtube import YoutubeIE

PREFERRED_CLIENTS = ['visionos', 'tv']


class FooEnhYoutubeIE(YoutubeIE, plugin_name='fooenh'):
    def _configuration_arg(self, key, default=None, *args, **kwargs):
        if key == 'player_client' and not kwargs.get('ie_key'):
            chosen = super()._configuration_arg(key, [], *args, **kwargs)
            if not chosen:
                return list(PREFERRED_CLIENTS)
            return chosen
        if default is None:
            return super()._configuration_arg(key, *args, **kwargs)
        return super()._configuration_arg(key, default, *args, **kwargs)

    def _real_extract(self, url):
        info = super()._real_extract(url)
        fmts = info.get('formats') or []
        if not info.get('is_live') and fmts:
            direct = [f for f in fmts if not str(f.get('protocol', '')).startswith('m3u8')]
            if any(f.get('acodec') not in (None, 'none') for f in direct):
                info['formats'] = direct
        return info
'@
function Install-FooEnhPlugin($dir) {
	$p = Join-Path $dir 'yt-dlp-plugins\fooenh\yt_dlp_plugins\extractor'
	New-Item -ItemType Directory -Force $p | Out-Null
	$f = Join-Path $p 'fooenh_youtube.py'
	if (-not (Test-Path $f) -or ((Get-Content $f -Raw) -replace '\s+', ' ').Trim() -ne ($fooenhPlugin -replace '\s+', ' ').Trim()) { Set-Content $f $fooenhPlugin -Encoding ascii; return $true }
	return $false
}

$tools = Join-Path $profileDir 'foo_enhancements-tools'
New-Item -ItemType Directory -Force $tools | Out-Null
$stamp = Join-Path $tools 'last-update.txt'
$age = if (Test-Path $stamp) { ((Get-Date) - (Get-Item $stamp).LastWriteTime).TotalDays } else { 999 }
# Background: weekly. Checking by hand: if more than a day has passed.
$weekly = ($age -gt 6) -or (($mode -eq 'manual') -and ($age -gt 1))
$tmp = Join-Path $env:TEMP ('fooenh-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $tmp | Out-Null

try {
	# --- yt-dlp: foo_youtube keeps it in profile\foo_youtube\managed\<id>\yt-dlp.exe (older versions: youtube-dl.exe)
	$managedRoot = Join-Path $profileDir 'foo_youtube\managed'
	$dirs = @(Get-ChildItem $managedRoot -Directory -ErrorAction SilentlyContinue | Where-Object { (Test-Path (Join-Path $_.FullName 'yt-dlp.exe')) -or (Test-Path (Join-Path $_.FullName 'youtube-dl.exe')) })
	# foo_youtube 3.10+ looks for yt-dlp.exe; older ones for youtube-dl.exe. Make sure the new name is there.
	foreach ($d in $dirs) {
		$new = Join-Path $d.FullName 'yt-dlp.exe'; $old = Join-Path $d.FullName 'youtube-dl.exe'
		if (-not (Test-Path $new) -and (Test-Path $old)) { try { Copy-Item $old $new; Note OK 'yt-dlp' 'set up for the new foo_youtube' } catch { Note FAIL 'yt-dlp' "couldn't copy to yt-dlp.exe: $($_.Exception.Message)" } }
	}
	if ($dirs.Count -eq 0) {
		$d = Join-Path $managedRoot 'ECE48F4B-AD0F-4AF8-A601-54701C63DC9E'
		New-Item -ItemType Directory -Force $d | Out-Null
		try {
			Invoke-WebRequest 'https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe' -OutFile (Join-Path $d 'yt-dlp.exe') -UseBasicParsing -Headers $ua
			Note OK 'yt-dlp' 'was missing, so it was downloaded'
		} catch { Note FAIL 'yt-dlp' "missing and couldn't download: $($_.Exception.Message)" }
		$dirs = @(Get-Item $d)
	}

	# --- Deno: a spare copy lives in foo_enhancements-tools, so it survives foo_youtube replacing its folder
	$deno = Join-Path $tools 'deno.exe'
	if (-not (Test-Path $deno)) {
		$found = $dirs | ForEach-Object { Join-Path $_.FullName 'deno.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
		if ($found) { Copy-Item $found $deno }
		else {
			try {
				$z = Join-Path $tmp 'deno.zip'
				Invoke-WebRequest 'https://github.com/denoland/deno/releases/latest/download/deno-x86_64-pc-windows-msvc.zip' -OutFile $z -UseBasicParsing -Headers $ua
				Expand-Archive $z (Join-Path $tmp 'deno') -Force
				Copy-Item (Join-Path $tmp 'deno\deno.exe') $deno
				Note OK 'Deno' 'was missing, so it was downloaded'
			} catch { Note WARN 'Deno' "couldn't download it, QuickJS will be used instead" }
		}
	}
	if ($weekly -and (Test-Path $deno)) {
		$before = (& $deno --version 2>$null | Select-Object -First 1)
		& $deno upgrade --quiet 2>&1 | Out-Null
		$after = (& $deno --version 2>$null | Select-Object -First 1)
		if ($before -ne $after) { Note OK 'Deno' "updated to $after" }
	}

	foreach ($d in $dirs) {
		$exe = Join-Path $d.FullName 'yt-dlp.exe'
		# Put Deno next to yt-dlp (where yt-dlp looks), refreshing it if the spare copy is newer.
		if (Test-Path $deno) {
			$target = Join-Path $d.FullName 'deno.exe'
			if (-not (Test-Path $target) -or (Get-Item $target).Length -ne (Get-Item $deno).Length) {
				try { Copy-Item $deno $target -Force; if ($mode -eq 'manual') { Note OK 'Deno' 'put back where yt-dlp can find it' } } catch {}
			}
		}
		if (Install-FooEnhPlugin $d.FullName) { Note OK 'yt-dlp' 'installed the fix that lets YouTube songs play in foo_youtube' }
		# Portable config next to yt-dlp: try Deno, then foo_youtube's QuickJS.
		$conf = @('--js-runtimes deno')
		if ($qjs -ne 'none' -and (Test-Path $qjs)) { $conf += "--js-runtimes `"quickjs:$qjs`"" }
		Set-Content (Join-Path $d.FullName 'yt-dlp.conf') ($conf -join "`r`n") -Encoding ascii
		# Keep yt-dlp current; YouTube changes often and old versions break.
		if ($weekly) {
			$before = (& $exe --version 2>$null)
			& $exe -U 2>&1 | Out-Null
			$after = (& $exe --version 2>$null)
			if ($before -ne $after) { Note OK 'yt-dlp' "updated from $before to $after" }
			elseif ($mode -eq 'manual') { Note OK 'yt-dlp' "up to date ($after)" }
		}
	}
	if ($weekly) { Set-Content $stamp (Get-Date -Format s) }

	# --- Manual check: actually try YouTube, no cookies.
	if ($mode -eq 'manual' -and $dirs.Count) {
		$exe = Join-Path $dirs[0].FullName 'yt-dlp.exe'
		# All tests at once: each yt-dlp run takes a few seconds, mostly starting up.
		$tests = [ordered]@{
			'Video'       = @('-f', 'ba', '--simulate', '--print', 'title', 'https://www.youtube.com/watch?v=jNQXAC9IVRw')
			'Search'      = @('--flat-playlist', '-I', '1', '--print', 'title', 'ytsearch1:audiobook')
			'Channel'     = @('--flat-playlist', '-I', '1', '--print', 'title', 'https://www.youtube.com/@YouTube/videos')
			'Playlist'    = @('--flat-playlist', '-I', '1', '--print', 'title', 'https://www.youtube.com/playlist?list=UUBR8-60-B28hp2BmDPdntcQ')
			'Live stream' = @('-f', 'ba', '--simulate', '--print', 'title', 'https://www.youtube.com/@LofiGirl/live')
		}
		$procs = [ordered]@{}
		foreach ($name in $tests.Keys) {
			$psi = New-Object System.Diagnostics.ProcessStartInfo
			$psi.FileName = $exe
			$psi.Arguments = (@('--no-warnings') + $tests[$name] | ForEach-Object { '"' + ($_ -replace '"', '\"') + '"' }) -join ' '
			$psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
			$psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true
			$pr = [System.Diagnostics.Process]::Start($psi)
			$procs[$name] = @{ p = $pr; out = $pr.StandardOutput.ReadToEndAsync(); err = $pr.StandardError.ReadToEndAsync() }
		}
		foreach ($name in $procs.Keys) {
			$x = $procs[$name]
			if (-not $x.p.WaitForExit(90000)) { try { $x.p.Kill() } catch {}; Note FAIL $name 'timed out'; continue }
			$o = $x.out.Result.Trim(); $e = $x.err.Result
			if ($x.p.ExitCode -eq 0 -and $o) { Note OK $name (($o -split "`n")[0].Trim()) }
			else { Note FAIL $name ((($e -split "`n") | Where-Object { $_ -match 'ERROR' } | Select-Object -First 1) -replace '^.*ERROR:\s*', '') }
		}
	}
}
catch { Note FAIL 'Maintenance' $_.Exception.Message }
finally {
	Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
	if ($result) { Set-Content $result ($lines -join "`r`n") -Encoding utf8 }
}
