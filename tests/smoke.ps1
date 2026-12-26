# Run after source\build.cmd. No administrator privileges or game required.
$ErrorActionPreference = 'Stop'
$app = (Resolve-Path (Join-Path $PSScriptRoot '..\PlayTrace.exe')).Path
$dir = Join-Path $env:TEMP ("PlayTrace-test-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
Write-Host "Recording 10 samples in $dir"
$process = Start-Process -FilePath $app -WorkingDirectory $dir -ArgumentList '--smoke' -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(60000)) { throw 'Timed out after one minute.' }
if ($process.ExitCode -ne 0) { throw "PlayTrace returned $($process.ExitCode)" }

$csv = @(Get-ChildItem -LiteralPath $dir -Filter 'test-*.csv')
if ($csv.Count -ne 1) { throw 'Expected exactly one CSV file.' }
$rows = @(Import-Csv -LiteralPath $csv[0].FullName)
if ($rows.Count -ne 10) { throw 'Expected 10 samples.' }
if (@($rows | Where-Object { $_.marker_at_s -ne '' }).Count -ne 1) {
    throw 'Expected a single marker.'
}
$previous = -1
foreach ($row in $rows) {
    if ([double]$row.elapsed_s -le $previous) { throw 'Elapsed times must increase.' }
    $previous = [double]$row.elapsed_s
    if ($row.gpu_pct -eq '' -or $row.gpu_mhz -eq '') {
        if ($row.low_clock_busy -ne '') { throw 'Missing sensors produced a warning flag.' }
    } else {
        $expected = [int](([double]$row.gpu_pct -ge 80) -and ([double]$row.gpu_mhz -le 310))
        if ($row.low_clock_busy -ne [string]$expected) { throw 'Incorrect busy clock flag.' }
    }
}
$html = [IO.Path]::ChangeExtension($csv[0].FullName, 'html')
$report = Get-Content -LiteralPath $html -Raw -Encoding UTF8
foreach ($line in (Get-Content -LiteralPath $csv[0].FullName | Select-Object -Skip 1)) {
    if (!$report.Contains($line)) { throw 'A CSV sample is missing from the report.' }
}
if (!$report.Contains('</script></html>')) { throw 'Incomplete HTML report.' }
Write-Host 'Passed. The test CSV and HTML remain in the temporary folder shown above.'
