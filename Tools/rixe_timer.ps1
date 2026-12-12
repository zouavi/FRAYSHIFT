# Live timers for the parallel sessions, in a small local window (costs no tokens).
# One status file per worktree in %TEMP%\rixe-status, "<worktree>.txt", UTF-8, one line:
#   Session name|Task|estimated minutes
# The countdown starts when the file is written. The Unreal step (build, tests,
# Blueprints, packaging) is read from the running processes.
# Usage: powershell -ExecutionPolicy Bypass -WindowStyle Hidden -File Tools\rixe_timer.ps1
Add-Type -AssemblyName System.Windows.Forms, System.Drawing

$statusDir = Join-Path $env:TEMP "rixe-status"
New-Item -ItemType Directory -Force $statusDir | Out-Null

function Format-Span([TimeSpan]$span) { "{0}:{1:00}:{2:00}" -f [int][Math]::Floor($span.TotalHours), $span.Minutes, $span.Seconds }

# Worktree name -> current Unreal step and its start time.
function Get-UnrealSteps {
    $steps = @{}
    $filter = "Name='UnrealEditor-Cmd.exe' or Name='dotnet.exe' or Name='cmd.exe'"
    foreach ($p in Get-CimInstance Win32_Process -Filter $filter -ErrorAction SilentlyContinue) {
        $line = [string]$p.CommandLine
        if ($line -notmatch "worktrees[\\/]+([^\\/`"]+)[\\/]+fps\.uproject") { continue }
        $name = $Matches[1]
        $step = if ($line -match "CompileAllBlueprints") { "Blueprints" }
                elseif ($line -match "Automation") { "Tests" }
                elseif ($line -match "BuildCookRun|-run=cook") { "Fabrication du jeu" }
                elseif ($line -match "UnrealBuildTool|Build\.bat") { "Compilation" }
                else { $null }
        if ($step) { $steps[$name] = @($step, $p.CreationDate) }
    }
    return $steps
}

$form = New-Object System.Windows.Forms.Form
$form.Text = "FRAYSHIFT - sessions"
$form.ClientSize = New-Object System.Drawing.Size(760, 170)
$form.StartPosition = "Manual"
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$form.Location = New-Object System.Drawing.Point(($screen.Right - 790), ($screen.Bottom - 220))

$list = New-Object System.Windows.Forms.ListView
$list.View = "Details"
$list.Dock = "Fill"
$list.FullRowSelect = $true
$list.Font = New-Object System.Drawing.Font("Segoe UI", 10)
foreach ($column in @(@("Session", 120), @("Tache", 240), @("Depuis", 70), @("Reste (estim.)", 115), @("Unreal", 195))) {
    [void]$list.Columns.Add($column[0], $column[1])
}
$form.Controls.Add($list)

$script:tick = 0
$script:steps = @{}
$refresh = {
    if ($script:tick % 10 -eq 0) { $script:steps = Get-UnrealSteps }
    $script:tick++
    $files = @(Get-ChildItem $statusDir -Filter *.txt -ErrorAction SilentlyContinue | Sort-Object Name)
    $rows = foreach ($file in $files) {
        $parts = ([string](Get-Content $file.FullName -TotalCount 1 -Encoding UTF8 -ErrorAction SilentlyContinue)) -split "\|"
        if ($parts.Count -lt 3) { continue }
        $elapsed = (Get-Date) - $file.LastWriteTime
        $minutes = 0
        [void][int]::TryParse($parts[2], [ref]$minutes)
        $left = [TimeSpan]::FromMinutes($minutes) - $elapsed
        $remaining = if ($minutes -le 0) { "termine" } elseif ($left.TotalSeconds -gt 0) { Format-Span $left } else { "depasse" }
        $unreal = ""
        if ($script:steps.ContainsKey($file.BaseName)) {
            $step = $script:steps[$file.BaseName]
            $unreal = "{0} {1}" -f $step[0], (Format-Span ((Get-Date) - $step[1]))
        }
        , @($parts[0], $parts[1], (Format-Span $elapsed), $remaining, $unreal)
    }
    $list.BeginUpdate()
    $list.Items.Clear()
    foreach ($row in $rows) {
        $item = New-Object System.Windows.Forms.ListViewItem([string]$row[0])
        foreach ($cell in $row[1..4]) { [void]$item.SubItems.Add([string]$cell) }
        [void]$list.Items.Add($item)
    }
    $list.EndUpdate()
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 1000
$timer.Add_Tick($refresh)
$form.Add_Shown({ & $refresh; $timer.Start() })
[void]$form.ShowDialog()
