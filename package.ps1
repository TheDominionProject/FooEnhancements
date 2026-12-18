# Packs the built DLLs into dist\foo_enhancements.fb2k-component (a zip foobar2000 installs directly).
# Entry names must use forward slashes, or foobar2000 won't recognise the x64 folder.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$root = $PSScriptRoot
New-Item -ItemType Directory -Force "$root\dist" | Out-Null
$out = "$root\dist\foo_enhancements.fb2k-component"
Remove-Item $out -ErrorAction SilentlyContinue
$zip = [IO.Compression.ZipFile]::Open($out, 'Create')
[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$root\build\Win32\foo_enhancements.dll", "foo_enhancements.dll") | Out-Null
[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$root\build\x64\foo_enhancements.dll", "x64/foo_enhancements.dll") | Out-Null
[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$root\third_party\nvda\nvdaControllerClient32.dll", "nvdaControllerClient32.dll") | Out-Null
[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$root\third_party\nvda\nvdaControllerClient64.dll", "x64/nvdaControllerClient64.dll") | Out-Null
[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$root\third_party\nvda\README.txt", "nvdaControllerClient-LICENSE.txt") | Out-Null
$zip.Dispose()
Write-Host "Created $out"
