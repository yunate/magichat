$ErrorActionPreference = 'Stop'

try {
    if (-not [IO.Path]::IsPathRooted($env:LOCALAPPDATA)) {
        throw 'LOCALAPPDATA must be an absolute path.'
    }
    $versionRoot = [IO.Path]::Combine($env:LOCALAPPDATA, 'MagicHat\version\')
    Get-Process | Where-Object {
        $_.Path -and $_.Path.StartsWith($versionRoot, [StringComparison]::OrdinalIgnoreCase) -and
        [IO.Path]::GetFileName($_.Path) -ieq 'MagicHat.exe'
    } | ForEach-Object {
        if (-not $_.HasExited) {
            Write-Output "[cleanup] Stopping MagicHat process $($_.Id)."
            Stop-Process -Id $_.Id -Force
            Wait-Process -InputObject $_ -Timeout 30
        }
    }

    $service = Get-Service | Where-Object { $_.Name -eq 'magichat' }
    if ($null -ne $service) {
        if ($service.Status -eq 'StartPending') {
            $service.WaitForStatus('Running', [TimeSpan]::FromSeconds(30))
        }
        if ($service.Status -ne 'Stopped') {
            if ($service.Status -ne 'StopPending') { $service.Stop() }
            $service.WaitForStatus('Stopped', [TimeSpan]::FromSeconds(30))
        }
        $service.Dispose()
        & "$env:SystemRoot\System32\sc.exe" delete magichat
        if ($LASTEXITCODE -ne 0) { throw "Failed to delete the MagicHat service ($LASTEXITCODE)." }
    }
    Write-Output '[cleanup] MagicHat processes and service are removed.'
    exit 0
} catch {
    [Console]::Error.WriteLine("[cleanup] $($_.Exception.Message)")
    exit 1
}
