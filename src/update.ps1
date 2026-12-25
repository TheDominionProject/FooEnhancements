# Foobar Enhancements: installs downloaded component updates while foobar2000 is closed, then reopens it.
# Args: foobarPid foobarExe arch(x64|x86) listFile resultFile
# listFile (UTF-8): one line per component: name|version|package file|folder the component is installed in
param($foobarPid, $exe, $arch, $list, $result)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$lines = New-Object System.Collections.Generic.List[string]
$work = Join-Path $env:TEMP ('fooenh-update-' + [guid]::NewGuid().ToString('N'))

$p = Get-Process -Id $foobarPid -ErrorAction SilentlyContinue
$closed = (-not $p) -or $p.WaitForExit(120000)
if (-not $closed) {
	$lines.Add("FAIL|Update|foobar2000 didn't close, so nothing was changed. Close any open foobar2000 windows and try again")
} else {
	Start-Sleep -Milliseconds 500
	foreach ($line in (Get-Content -LiteralPath $list -Encoding UTF8)) {
		if (-not $line.Trim()) { continue }
		$name, $version, $package, $target = $line.Split('|')
		$backup = Join-Path $work ([guid]::NewGuid().ToString('N'))
		$done = New-Object System.Collections.Generic.List[string]
		$zip = $null
		try {
			New-Item -ItemType Directory -Force $backup | Out-Null
			$zip = [IO.Compression.ZipFile]::OpenRead($package)
			# 64-bit files are in the package's x64 folder; 32-bit ones are at the top, next to folders for other versions.
			$files = @(foreach ($e in $zip.Entries) {
				$n = $e.FullName.Replace('\', '/')
				if ($n.EndsWith('/') -or $n -match '(^|/)\.\.(/|$)') { continue }
				if ($arch -eq 'x64') { if ($n -like 'x64/*') { @{ entry = $e; rel = $n.Substring(4).Replace('/', '\') } } }
				elseif ($n -notmatch '^(x64|arm64ec|arm64)/') { @{ entry = $e; rel = $n.Replace('/', '\') } }
			})
			if (-not ($files | Where-Object { $_.rel -like '*.dll' })) { throw "the download has no $arch version in it" }
			foreach ($f in $files) {
				$rel = $f.rel; $to = Join-Path $target $rel
				if (Test-Path -LiteralPath $to) {
					$b = Join-Path $backup $rel; [void][IO.Directory]::CreateDirectory((Split-Path $b))
					Copy-Item -LiteralPath $to $b
				}
				[void][IO.Directory]::CreateDirectory((Split-Path $to))
				$done.Add($rel)
				[IO.Compression.ZipFileExtensions]::ExtractToFile($f.entry, $to, $true)
			}
			$lines.Add("OK|$name|updated to $version")
		} catch {
			$why = $_.Exception.Message
			foreach ($rel in $done) {
				$b = Join-Path $backup $rel; $to = Join-Path $target $rel
				try { if (Test-Path -LiteralPath $b) { Copy-Item -LiteralPath $b $to -Force } elseif (Test-Path -LiteralPath $to) { Remove-Item -LiteralPath $to -Force } } catch {}
			}
			$lines.Add("FAIL|$name|the update failed and the old version was put back: $why")
		} finally { if ($zip) { $zip.Dispose() } }
	}
}
try { [IO.File]::WriteAllLines($result, $lines, (New-Object Text.UTF8Encoding $false)) } catch {}
Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
Start-Process -FilePath $exe
