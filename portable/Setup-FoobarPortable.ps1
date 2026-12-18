# Builds a portable foobar2000 with FooEnhancements, foo_youtube, yt-dlp and Deno.
# Everything is downloaded from its official source, so nothing is redistributed.
# Usage: run Setup-FoobarPortable.cmd, or:  powershell -ExecutionPolicy Bypass -File Setup-FoobarPortable.ps1 [-Destination C:\foobar2000]
param([string]$Destination = "", [switch]$NoLaunch)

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

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # much faster downloads
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$repo = 'TheDominionProject/FooEnhancements'
$ua = @{ 'User-Agent' = 'FooEnhancements-setup' }

function Say($m) { Write-Host $m }
function Get-File($url, $out) { Invoke-WebRequest $url -OutFile $out -UseBasicParsing -Headers $ua }

Say "foobar2000 Portable setup, with FooEnhancements"
Say ""
if (-not $Destination) {
	$default = 'C:\foobar2000'
	if (Test-Path $default) { $default = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'foobar2000 Portable' }
	$answer = Read-Host "Where should it go? Press Enter for $default"
	$Destination = if ($answer.Trim()) { $answer.Trim().Trim('"') } else { $default }
}
if ((Test-Path $Destination) -and (Get-ChildItem $Destination -Force | Select-Object -First 1)) {
	Say "That folder isn't empty: $Destination"
	Say "Pick an empty or new folder so nothing gets overwritten."
	exit 1
}

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("fooenh-setup-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $tmp | Out-Null
try {
	# 1. foobar2000, from the official site, installed in portable mode.
	Say "Downloading foobar2000..."
	$page = (Invoke-WebRequest 'https://www.foobar2000.org/windows' -UseBasicParsing -Headers $ua).Content
	$m = [regex]::Match($page, '/downloads/(foobar2000-x64_v[\d.]+\.exe)')
	if (-not $m.Success) { throw "Couldn't find the foobar2000 download link." }
	$fbExe = Join-Path $tmp $m.Groups[1].Value
	Get-File ("https://www.foobar2000.org" + $m.Value) $fbExe
	$sig = Get-AuthenticodeSignature $fbExe
	if ($sig.Status -ne 'Valid') { throw "The foobar2000 installer's signature isn't valid ($($sig.Status))." }
	Say "Installing $($m.Groups[1].Value) in portable mode..."
	$p = Start-Process $fbExe -ArgumentList '/S', '/PORTABLE', "/D=$Destination" -PassThru -Wait
	if (-not (Test-Path (Join-Path $Destination 'foobar2000.exe'))) { throw "foobar2000 didn't install (exit code $($p.ExitCode))." }
	if (-not (Test-Path (Join-Path $Destination 'portable_mode_enabled'))) { New-Item (Join-Path $Destination 'portable_mode_enabled') -ItemType File | Out-Null }
	Remove-Item (Join-Path $Destination 'installer.ini') -ErrorAction SilentlyContinue

	$profile = Join-Path $Destination 'profile'
	$uc = Join-Path $profile 'user-components-x64'
	New-Item -ItemType Directory -Force $uc | Out-Null
	Add-Type -AssemblyName System.IO.Compression.FileSystem

	function Install-Component($pkg, $name) {
		$x = Join-Path $tmp "$name-unpacked"
		[IO.Compression.ZipFile]::ExtractToDirectory($pkg, $x)
		$src = if (Test-Path (Join-Path $x 'x64')) { Join-Path $x 'x64' } else { $x }
		$dst = Join-Path $uc $name
		New-Item -ItemType Directory -Force $dst | Out-Null
		Copy-Item (Join-Path $src '*') $dst -Recurse -Force
		Get-ChildItem $x -File | Where-Object { $_.Extension -ne '.dll' } | Copy-Item -Destination $dst -Force
	}

	# 2. FooEnhancements, from this project's latest GitHub release.
	Say "Downloading FooEnhancements..."
	$local = if ($PSScriptRoot) { Get-ChildItem $PSScriptRoot -Filter 'foo_enhancements*.fb2k-component' -ErrorAction SilentlyContinue | Select-Object -First 1 }
	$enh = Join-Path $tmp 'foo_enhancements.fb2k-component'
	if ($local) { Copy-Item $local.FullName $enh }
	else {
		$rel = Invoke-RestMethod "https://api.github.com/repos/$repo/releases/latest" -Headers $ua
		$asset = $rel.assets | Where-Object name -like '*.fb2k-component' | Select-Object -First 1
		Get-File $asset.browser_download_url $enh
		foreach ($doc in 'Guide.html') { try { Get-File "https://raw.githubusercontent.com/$repo/$($rel.tag_name)/$doc" (Join-Path $Destination $doc) } catch {} }
	}
	Install-Component $enh 'foo_enhancements'

	# 3. foo_youtube, from its author's site.
	Say "Downloading foo_youtube..."
	$fyPage = (Invoke-WebRequest 'https://fy.3dyd.com/download/' -UseBasicParsing -Headers $ua).Content
	$fm = [regex]::Match($fyPage, 'foo_youtube_[\d.]+\.fb2k-component')
	if (-not $fm.Success) { throw "Couldn't find the foo_youtube download link." }
	$fy = Join-Path $tmp $fm.Value
	Get-File "https://fy.3dyd.com/download/$($fm.Value)" $fy
	Install-Component $fy 'foo_youtube'

	# 4. yt-dlp and Deno, where foo_youtube looks for its downloader.
	$managed = Join-Path $profile 'foo_youtube\managed\ECE48F4B-AD0F-4AF8-A601-54701C63DC9E'
	New-Item -ItemType Directory -Force $managed | Out-Null
	Say "Downloading yt-dlp..."
	Get-File 'https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe' (Join-Path $managed 'yt-dlp.exe')
	Install-FooEnhPlugin $managed | Out-Null
	# foo_youtube settings saved by foo_youtube itself: defaults plus yt-dlp source = Managed.
	$cfgDir = Join-Path $profile 'configuration'; New-Item -ItemType Directory -Force $cfgDir | Out-Null
	$cfgFile = Join-Path $cfgDir 'foo_youtube.dll.cfg'
	if (-not (Test-Path $cfgFile)) { Get-File 'https://raw.githubusercontent.com/TheDominionProject/FooEnhancements/main/src/foo_youtube-template.cfg' $cfgFile }
	Say "Downloading Deno (yt-dlp needs it for YouTube)..."
	$dz = Join-Path $tmp 'deno.zip'
	Get-File 'https://github.com/denoland/deno/releases/latest/download/deno-x86_64-pc-windows-msvc.zip' $dz
	[IO.Compression.ZipFile]::ExtractToDirectory($dz, (Join-Path $tmp 'deno'))
	Copy-Item (Join-Path $tmp 'deno\deno.exe') $managed

	Say ""
	Say "Done. foobar2000 Portable is in $Destination"
	Say "Open Guide.html there for how everything works."
	if (-not $NoLaunch) { Start-Process (Join-Path $Destination 'foobar2000.exe') }
}
catch {
	Say ""
	Say "Setup stopped: $($_.Exception.Message)"
	exit 1
}
finally {
	Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
