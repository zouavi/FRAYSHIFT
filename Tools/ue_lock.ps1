# Shared Unreal lock for parallel sessions: a directory, plus owner.txt naming the
# holding PowerShell process so a lock left by a killed session can be reclaimed.
# A lock without owner.txt (taken by hand with mkdir) is never reclaimed.

function Test-UeLockOwnerGone([string]$Lock) {
    $owner = Join-Path $Lock "owner.txt"
    $text = Get-Content $owner -Raw -ErrorAction SilentlyContinue
    if (-not $text -or $text -notmatch "^(\d+) (\d+)") { return $false }
    $process = Get-Process -Id ([int]$Matches[1]) -ErrorAction SilentlyContinue
    return (-not $process) -or ($process.StartTime.Ticks -ne [long]$Matches[2])
}

# Returns $true when the lock was taken, $false if it is still held after the deadline.
function Enter-UeLock([string]$Lock, [datetime]$Deadline, [int]$PollSeconds = 20) {
    while ($true) {
        try {
            New-Item -ItemType Directory $Lock -ErrorAction Stop | Out-Null
            Set-Content (Join-Path $Lock "owner.txt") ("{0} {1}" -f $PID, (Get-Process -Id $PID).StartTime.Ticks)
            return $true
        }
        catch {
            if (Test-UeLockOwnerGone $Lock) {
                # One reclaimer at a time, and the owner is checked again inside the mutex.
                $mutex = New-Object System.Threading.Mutex($false, "rixe-ue-lock-reclaim")
                try {
                    try { $null = $mutex.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
                    if (Test-UeLockOwnerGone $Lock) { Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue }
                }
                finally { $mutex.ReleaseMutex(); $mutex.Dispose() }
                continue
            }
            if ((Get-Date) -gt $Deadline) { return $false }
            Start-Sleep -Seconds $PollSeconds
        }
    }
}

function Exit-UeLock([string]$Lock) { Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue }
