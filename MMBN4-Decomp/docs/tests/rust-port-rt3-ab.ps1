# RT-3 A/B: the PowerShell merge gate and `mmbn-qa gate` on the same build of one worktree; compares
# verdicts and numbers, then prints each one's wall time. Run on a quiet machine. See rust-port-rt3.md.
#
#   powershell -ExecutionPolicy Bypass -File rust-port-rt3-ab.ps1 -Tree <worktree root> [-SkipBuild] [-RustFirst]
#
# -Ref: the folder with copies of the PowerShell gate (gate-r2.ps1, s0-ref.ps1, s0-corpus.ps1, s0-gcc.sh,
# pet-diff.ps1). Their paths are rewritten into -Work, so neither the originals nor their outputs are touched.
# -Hle: the folder with the PowerShell gate's saves and rs_forced.gba (default: <Ref>\..\hle).
param(
    [Parameter(Mandatory = $true)][string]$Tree,
    [string]$Gate = "",
    [string]$Ref = "$env:TEMP\claude\867d232da72fed76\2fb7b0bb-32e6-4b64-88e4-7bb45825f738\scratchpad\s4-gate-ref",
    [string]$Hle = "",
    [string]$Work = "$env:TEMP\mmbn-gate-ab",
    [switch]$SkipBuild,
    [switch]$RustFirst
)
$Tree = (Resolve-Path $Tree).Path.TrimEnd('\')
if (-not $Gate) { $Gate = "$PSScriptRoot\..\..\decomp\tools\rust\target\release\mmbn-qa.exe" }
$Gate = (Resolve-Path $Gate -ErrorAction Stop).Path
$Ref = (Resolve-Path $Ref -ErrorAction Stop).Path
if (-not $Hle) { $Hle = Join-Path (Split-Path $Ref) "hle" }
$game = "$Tree\MMBN4-Decomp"
function ConvertTo-WslPath([string]$p) { "/mnt/" + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/') }

if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
$ps = "$Work\ps"; $rs = "$Work\rust"
New-Item -ItemType Directory -Force "$ps\hle", "$ps\s0\r2" | Out-Null

if (-not $SkipBuild) {
    & $Gate gate $Tree --steps build --out "$Work\build"
    if ($LASTEXITCODE -ne 0) { "A/B: the build failed"; exit 1 }
}

# the PowerShell gate, pointed at -Tree and -Work, without its cargo and build lines (both sides use one build)
$oldTree = 'C:\proyectos\MMBN-Decomp\.claude\worktrees\step0'
$oldSc = '$env:TEMP\claude\867d232da72fed76\2fb7b0bb-32e6-4b64-88e4-7bb45825f738\scratchpad'
$oldScWsl = '/mnt/c/Users/test/AppData/Local/Temp/claude/867d232da72fed76/2fb7b0bb-32e6-4b64-88e4-7bb45825f738/scratchpad'
foreach ($f in "gate-r2.ps1", "s0-ref.ps1", "s0-corpus.ps1", "s0-gcc.sh", "pet-diff.ps1") {
    $t = [IO.File]::ReadAllText("$Ref\$f")
    if ($f -eq "gate-r2.ps1") { $t = ($t -split "`n" | Where-Object { $_ -notmatch '^"== (cargo|build)"' }) -join "`n" }
    $t = $t.Replace($oldSc, $ps).Replace($oldScWsl, (ConvertTo-WslPath $ps)).Replace($oldTree, $Tree)
    $t = $t.Replace((ConvertTo-WslPath $oldTree), (ConvertTo-WslPath $Tree))
    if ($t -match 'worktrees[\\/]step0' -and $Tree -notmatch 'step0$') { "A/B: $f still points at step0"; exit 1 }
    [IO.File]::WriteAllText("$ps\$f", $t)
}
foreach ($f in "rs_souls.sav", "bm_souls.sav", "rs_early.sav", "rs_forced.gba") { Copy-Item "$Hle\$f" "$ps\hle\$f" -ErrorAction Stop }

[Console]::OutputEncoding = [Text.Encoding]::UTF8  # WSL output (gcc quotes) in the PowerShell gate
$times = @{}
function Invoke-PsGate {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    Push-Location $game
    & "$ps\gate-r2.ps1" 2>&1 | Out-String -Width 100000 | Out-File -Encoding utf8 "$ps\gate.log"
    Pop-Location
    Remove-Item Env:MMBN_PY_TOOLS -ErrorAction SilentlyContinue
    $times.ps = $sw.Elapsed
}
function Invoke-RustGate {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    & $Gate gate $Tree --out $rs --steps ref,diff,gcc,decomp,smoke,pet,wiiu | Out-Host
    $script:rustExit = $LASTEXITCODE
    $times.rust = $sw.Elapsed
}
Remove-Item Env:MMBN_PY_TOOLS -ErrorAction SilentlyContinue
if ($RustFirst) { Invoke-RustGate; Invoke-PsGate } else { Invoke-PsGate; Invoke-RustGate }

# ---------- compare ----------
$result = New-Object System.Collections.Generic.List[string]
$script:differs = 0
function Compare-Item2([string]$name, $a, $b, [switch]$MayBeEmpty) {
    $a = (@($a) | ForEach-Object { "$_".TrimEnd() }) -join "`n"
    $b = (@($b) | ForEach-Object { "$_".TrimEnd() }) -join "`n"
    if ($a -ceq $b -and ($a -or $MayBeEmpty)) { $result.Add("same       $name"); return }
    $script:differs++
    $result.Add("DIFFERENT  $name")
    $result.Add("  powershell: " + $(if ($a.Length -gt 600) { $a.Substring(0, 600) + " ..." } else { $a }))
    $result.Add("  rust:       " + $(if ($b.Length -gt 600) { $b.Substring(0, 600) + " ..." } else { $b }))
}
function Read-Match($path, $pattern) { if (Test-Path $path) { Get-Content -Encoding UTF8 $path | Where-Object { $_ -cmatch $pattern } } }
$log = Get-Content "$ps\gate.log"
function Get-Section($from, $to) {
    $on = $false
    foreach ($l in $log) { if ($l -like "$to*") { $on = $false }; if ($on -and $l.Trim()) { $l }; if ($l -like "$from*") { $on = $true } }
}

foreach ($n in "fuzz_rs", "fuzz_bm", "walk_rs", "battle_bm", "forced_rs") {
    $a = @(Read-Match "$ps\s0\r2\$n.txt" '^check '); $b = @(Read-Match "$rs\$n.txt" '^check ')
    Compare-Item2 "ref $n check rows ($($a.Count) / $($b.Count))" $a $b
}
$psDiff = @($log | Where-Object { $_ -cmatch '^diff game=' })
$rsDiff = @(foreach ($n in "diff_walk_rs", "diff_battle_bm", "diff_forced_rs", "pet_rs_diff", "pet_bm_diff") { Read-Match "$rs\$n.txt" '^diff game=' })
Compare-Item2 "diff lines ($($psDiff.Count) / $($rsDiff.Count))" $psDiff $rsDiff
Compare-Item2 "pet check game= lines" @($log | Where-Object { $_ -cmatch '^game=' }) @(foreach ($n in "pet_rs_check", "pet_bm_check") { Read-Match "$rs\$n.txt" '^game=' })
Compare-Item2 "pet check bad rows" @($log | Where-Object { $_ -cmatch '^check .*bad=[1-9]' }) @(foreach ($n in "pet_rs_check", "pet_bm_check") { Read-Match "$rs\$n.txt" '^check .*bad=[1-9]' }) -MayBeEmpty
Compare-Item2 "gcc findings" @(Get-Section "== gcc" "gcc done" | Where-Object { $_ -ne "done" }) @(if (Test-Path "$rs\gcc.txt") { Get-Content -Encoding UTF8 "$rs\gcc.txt" | Where-Object { $_ -notlike "done files=*" } } else { "no rust gcc output" }) -MayBeEmpty
$rsDecomp = @(foreach ($n in "modern-check", "modern-test", "compare_rs", "compare_bm") {
        if (Test-Path "$rs\decomp_$n.txt") { Get-Content "$rs\decomp_$n.txt" | Where-Object { $_.Trim() } | Select-Object -Last 1 } })
Compare-Item2 "decomp result lines" @(Get-Section "== decomp" "== smoke py") $rsDecomp
foreach ($n in "smoke_py", "smoke_rs") {
    Compare-Item2 "$n hle lines" @(Read-Match "$ps\s0\r2\$n.txt" 'hle') @(Read-Match "$rs\$n.txt" 'hle')
}
$psWiiu = [bool](@(Get-Section "== wiiu" "== end") -match 'emu_mgba')
$rsWiiu = [bool](Read-Match "$rs\wiiu.txt" 'emu_mgba')
Compare-Item2 "emu_mgba.c changed" $psWiiu $rsWiiu
foreach ($f in "rs_souls.sav", "bm_souls.sav", "rs_early.sav", "rs_forced.gba") {
    Compare-Item2 "input $f" (Get-FileHash "$ps\hle\$f").Hash $(if (Test-Path "$rs\inputs\$f") { (Get-FileHash "$rs\inputs\$f").Hash } else { "missing" })
}

$result.Add("")
$result.Add("differences: $script:differs")
$result.Add("rust gate exit: $script:rustExit")
$result.Add(("wall time, without the build: powershell {0:N1} s, rust {1:N1} s ({2} first)" -f $times.ps.TotalSeconds, $times.rust.TotalSeconds, $(if ($RustFirst) { "rust" } else { "powershell" })))
$result | Out-File -Encoding utf8 "$Work\ab-result.txt"
$result
"logs: $Work"
if ($script:differs) { exit 1 }
