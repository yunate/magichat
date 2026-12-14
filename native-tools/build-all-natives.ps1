param(
  [string] $ManifestPath = (Join-Path $PSScriptRoot "native-projects.json"),
  [string] $CheckProject = "",
  [string] $BuildProject = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Resolve-NativePath {
  param(
    [Parameter(Mandatory = $true)]
    [string] $RelativePath
  )

  if ([string]::IsNullOrWhiteSpace($RelativePath)) {
    throw "Native project path must not be blank."
  }

  $fullPath = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot $RelativePath))
  $workspaceRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..")).TrimEnd("\")
  $workspacePrefix = "$workspaceRoot\"
  if (-not $fullPath.StartsWith($workspacePrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw "Native project path escapes workspace: $RelativePath"
  }
  return $fullPath
}

function Get-Sha256Hash {
  param(
    [Parameter(Mandatory = $true)]
    [string] $Path
  )

  $stream = [IO.File]::OpenRead($Path)
  $sha256 = [Security.Cryptography.SHA256]::Create()
  try {
    return ([BitConverter]::ToString($sha256.ComputeHash($stream))).Replace("-", "").ToLowerInvariant()
  } finally {
    $sha256.Dispose()
    $stream.Dispose()
  }
}

function Get-SourceHash {
  param(
    [Parameter(Mandatory = $true)]
    [object[]] $InputPaths
  )

  $files = foreach ($inputPathValue in $InputPaths) {
    if (-not ($inputPathValue -is [string])) {
      throw "Native project input path must be a string."
    }
    $inputPath = Resolve-NativePath $inputPathValue
    if (-not (Test-Path -LiteralPath $inputPath)) {
      throw "Native project input does not exist: $inputPathValue"
    }
    if (Test-Path -LiteralPath $inputPath -PathType Container) {
      Get-ChildItem -LiteralPath $inputPath -Recurse -File
    } else {
      Get-Item -LiteralPath $inputPath
    }
  }

  $workspaceRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..")).TrimEnd("\")
  $entries = $files |
    Sort-Object -Property FullName -Unique |
    ForEach-Object {
      $relativePath = $_.FullName.Substring($workspaceRoot.Length + 1).Replace("\", "/")
      $fileHash = Get-Sha256Hash $_.FullName
      "$relativePath|$fileHash"
    }
  $content = [Text.Encoding]::UTF8.GetBytes(($entries -join "`n"))
  $sha256 = [Security.Cryptography.SHA256]::Create()
  try {
    return ([BitConverter]::ToString($sha256.ComputeHash($content))).Replace("-", "").ToLowerInvariant()
  } finally {
    $sha256.Dispose()
  }
}

function Get-TargetHash {
  param(
    [Parameter(Mandatory = $true)]
    [string] $TargetPath
  )

  return Get-Sha256Hash $TargetPath
}

function Save-Manifest {
  param(
    [Parameter(Mandatory = $true)]
    [object] $Manifest
  )

  $temporaryPath = "$ManifestPath.tmp"
  $json = $Manifest | ConvertTo-Json -Depth 8
  [IO.File]::WriteAllText(
    $temporaryPath,
    "$json`n",
    (New-Object Text.UTF8Encoding($false))
  )
  Move-Item -LiteralPath $temporaryPath -Destination $ManifestPath -Force
}

try {
  if ($CheckProject -ne "" -and $BuildProject -ne "") {
    throw "CheckProject and BuildProject cannot be combined."
  }
  if (-not (Test-Path -LiteralPath $ManifestPath -PathType Leaf)) {
    throw "Native project manifest does not exist: $ManifestPath"
  }
  $manifest = Get-Content -LiteralPath $ManifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
  if ($manifest.version -ne 1 -or $null -eq $manifest.projects) {
    throw "Native project manifest is invalid."
  }

  $projects = @($manifest.projects)
  $selectedProject = if ($CheckProject -ne "") { $CheckProject } else { $BuildProject }
  if ($selectedProject -ne "") {
    $projects = @($projects | Where-Object { $_.name -eq $selectedProject })
    if ($projects.Count -ne 1) {
      throw "Native project was not found or is duplicated: $selectedProject"
    }
    if ($BuildProject -ne "" -and $projects[0].inputPaths -contains "vendor/dd/bin/Release_x64/ddbase.lib") {
      $projects = @($manifest.projects | Where-Object { $_.name -eq "ddbase" }) + $projects
    }
  }

  if ($CheckProject -eq "" -and $env:MAGICHAT_DD_SYNCED -ne "1") {
    & (Join-Path $PSScriptRoot "vendor\update-dd.bat")
    if ($LASTEXITCODE -ne 0) { throw "Failed to update dd from main." }
  }

  foreach ($project in $projects) {
    if ([string]::IsNullOrWhiteSpace([string] $project.name)) {
      throw "Native project name must not be blank."
    }
    $buildScript = Resolve-NativePath ([string] $project.buildScript)
    $targetPath = Resolve-NativePath ([string] $project.targetPath)
    if (-not (Test-Path -LiteralPath $buildScript -PathType Leaf)) {
      throw "Native build script does not exist: $($project.buildScript)"
    }

    $sourceHash = Get-SourceHash $project.inputPaths
    $targetExists = Test-Path -LiteralPath $targetPath -PathType Leaf
    $targetHash = if ($targetExists) { Get-TargetHash $targetPath } else { "" }
    $isCurrent = $targetExists `
      -and $sourceHash -eq [string] $project.sourceHash `
      -and $targetHash -eq [string] $project.targetHash
    if ($CheckProject -ne "") {
      if ($isCurrent) {
        Write-Host "[native] $($project.name) is current."
        exit 0
      }
      Write-Host "[native] $($project.name) requires a build."
      exit 2
    }
    if ($isCurrent) {
      Write-Host "[native] $($project.name) is current; skipping."
      continue
    }

    Write-Host "[native] Building $($project.name)..."
    $global:LASTEXITCODE = 0
    $previousSync = $env:MAGICHAT_DD_SYNCED
    try {
      $env:MAGICHAT_DD_SYNCED = "1"
      & $buildScript
    } finally {
      $env:MAGICHAT_DD_SYNCED = $previousSync
    }
    if ($LASTEXITCODE -ne 0) {
      throw "Native build failed for $($project.name) with exit code $LASTEXITCODE."
    }
    if (-not (Test-Path -LiteralPath $targetPath -PathType Leaf)) {
      throw "Native build did not create target: $($project.targetPath)"
    }

    $completedSourceHash = Get-SourceHash $project.inputPaths
    if ($completedSourceHash -ne $sourceHash) {
      throw "Native sources changed while building $($project.name)."
    }
    $project.sourceHash = $completedSourceHash
    $project.targetHash = Get-TargetHash $targetPath
    Save-Manifest $manifest
  }
} catch {
  Write-Error $_.Exception.Message
  exit 1
}
