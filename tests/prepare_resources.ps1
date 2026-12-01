param(
    [Parameter(Mandatory)][string]$ProjectDir,
    [Parameter(Mandatory)][string]$WorkRoot
)

$ErrorActionPreference = 'Stop'
foreach ($name in @('river_edit', 'doll_lod_parity', 'cave_work')) {
    $work = Join-Path $WorkRoot $name
    New-Item -ItemType Directory -Force -Path $work | Out-Null
    foreach ($resource in @('content', 'src')) {
        $link = Join-Path $work $resource
        if (!(Test-Path -LiteralPath $link)) {
            New-Item -ItemType Junction -Path $link -Target (Join-Path $ProjectDir $resource) | Out-Null
        }
    }
}
