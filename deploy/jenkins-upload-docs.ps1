param(
    [string]$SourceDir = "docs\www",
    [string]$UploadUrl,
    [string]$Token,
    [int]$ChunkMaxBytes = 30MB
)

Add-Type -AssemblyName System.IO.Compression.FileSystem

$srcFull = (Resolve-Path $SourceDir).Path
$files = Get-ChildItem $srcFull -Recurse -File | Sort-Object Length -Descending
$chunk = 1
$batch = @()
$batchSize = 0

function Upload-Chunk($chunkNum, $fileList) {
    $zipPath = "docs-www-$chunkNum.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }

    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
    foreach ($f in $fileList) {
        $entryName = $f.FullName.Substring($srcFull.Length + 1).Replace('\', '/')
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, $entryName, 'Optimal') | Out-Null
    }
    $zip.Dispose()

    $size = [math]::Round((Get-Item $zipPath).Length / 1MB, 1)
    Write-Host "*** Uploading chunk $chunkNum ($size MB, $($fileList.Count) files)..."

    $url = "$UploadUrl`?token=$Token"
    & curl.exe -f -F "file=@$zipPath" $url --connect-timeout 30 --max-time 300 2>&1
    $ok = $LASTEXITCODE -eq 0
    Remove-Item $zipPath
    Write-Host ""
    return $ok
}

foreach ($f in $files) {
    if ($f.Length -gt $ChunkMaxBytes) {
        # Single file exceeds chunk size — upload alone
        if ($batch.Count -gt 0) {
            if (-not (Upload-Chunk $chunk $batch)) { exit 1 }
            $chunk++
        }
        if (-not (Upload-Chunk $chunk @($f))) { exit 1 }
        $chunk++
        $batch = @()
        $batchSize = 0
        continue
    }

    if ($batchSize + $f.Length -gt $ChunkMaxBytes -and $batch.Count -gt 0) {
        if (-not (Upload-Chunk $chunk $batch)) { exit 1 }
        $chunk++
        $batch = @()
        $batchSize = 0
    }

    $batch += $f
    $batchSize += $f.Length
}

if ($batch.Count -gt 0) {
    if (-not (Upload-Chunk $chunk $batch)) { exit 1 }
}

Write-Host "*** All $chunk chunk(s) uploaded successfully."
