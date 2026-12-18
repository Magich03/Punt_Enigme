param(
    [Parameter(Mandatory=$true)][string]$InputPath,
    [Parameter(Mandatory=$true)][string]$SymbolName,
    [string]$OutputPath
)

$resolvedInput = (Resolve-Path -LiteralPath $InputPath).Path
$bytes = [System.IO.File]::ReadAllBytes($resolvedInput)

$sb = New-Object System.Text.StringBuilder ($bytes.Length * 6 + 64)
[void]$sb.Append("static unsigned char ").Append($SymbolName).Append("[] = {`n    ")
for ($i = 0; $i -lt $bytes.Length; $i++) {
    [void]$sb.AppendFormat("0x{0:x2},", $bytes[$i])
    if (($i % 20) -eq 19) {
        [void]$sb.Append("`n    ")
    }
}
[void]$sb.Append("0x00`n};`n")

if ($OutputPath) {
    $dir = [System.IO.Path]::GetDirectoryName($OutputPath)
    if ($dir -and -not (Test-Path -LiteralPath $dir)) {
        [void](New-Item -ItemType Directory -Path $dir -Force)
    }
    [System.IO.File]::WriteAllText($OutputPath, $sb.ToString(), [System.Text.Encoding]::ASCII)
} else {
    [Console]::Out.Write($sb.ToString())
}
