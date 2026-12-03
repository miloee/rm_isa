$ErrorActionPreference = 'Continue'
$bk = 'D:\dsh_workspace\_evidence\registry-backup\msi-cleanup'
New-Item -ItemType Directory $bk -Force | Out-Null
$log = Join-Path $bk 'cleanup.log'
function W($m) { $m | Tee-Object -FilePath $log -Append }

W "=== start $(Get-Date -Format o) ==="
W ("elevated=" + ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator))

# ---- 备份 ----
$exports = @{
  'classes-installer-products' = 'HKLM\Software\Classes\Installer\Products'
  'installer-userdata'         = 'HKLM\Software\Microsoft\Windows\CurrentVersion\Installer\UserData'
  'hklm-uninstall'             = 'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall'
  'hkcu-uninstall'             = 'HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall'
  'hkcu-installer-products'    = 'HKCU\Software\Microsoft\Installer\Products'
  'hkcu-pythoncore'            = 'HKCU\Software\Python\PythonCore'
}
foreach ($k in $exports.Keys) {
  $f = Join-Path $bk ($k + '.reg')
  reg export $exports[$k] $f /y 2>&1 | Out-Null
  W ("backup {0}: {1}" -f $k, (Test-Path $f))
}

# ---- 找出 Python 3.11.9 的 ARP 条目 ----
$sid = 'S-1-5-21-595272355-1447200160-3427974272-500'
$arp = @(
  @{ Path = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall'; Root = 'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall' },
  @{ Path = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall'; Root = 'HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall' }
)
$targets = @()
foreach ($a in $arp) {
  foreach ($k in Get-ChildItem $a.Path -ErrorAction SilentlyContinue) {
    $p = Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue
    if ($p.DisplayName -like 'Python 3.11.9*') {
      $targets += [pscustomobject]@{ Name = $p.DisplayName; Key = $a.Root + '\' + $k.PSChildName; RegPath = $k.PSPath }
    }
  }
}
W ("待清理 ARP 条目: " + $targets.Count)
foreach ($t in $targets) { W ("  - " + $t.Name + "  [" + $t.Key + "]") }

# ---- 名称 -> packed 产品键 ----
$prodMap = @{}
foreach ($root in 'HKLM:\Software\Classes\Installer\Products', 'HKCU:\Software\Classes\Installer\Products', 'HKCU:\Software\Microsoft\Installer\Products') {
  foreach ($k in Get-ChildItem $root -ErrorAction SilentlyContinue) {
    $p = Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue
    if ($p.ProductName) { $prodMap[$p.ProductName] = $k.PSChildName }
  }
}

# ---- 删除 ----
foreach ($t in $targets) {
  # ARP
  Remove-Item -LiteralPath $t.RegPath -Recurse -Force -ErrorAction SilentlyContinue
  W ("arp removed: {0} -> {1}" -f $t.Name, (-not (Test-Path $t.RegPath)))

  $packed = $prodMap[$t.Name]
  if (-not $packed) { W ("  no packed key for " + $t.Name); continue }

  $paths = @(
    "HKLM:\Software\Classes\Installer\Products\$packed",
    "HKCU:\Software\Classes\Installer\Products\$packed",
    "HKCU:\Software\Microsoft\Installer\Products\$packed",
    "HKLM:\Software\Microsoft\Windows\CurrentVersion\Installer\UserData\$sid\Products\$packed"
  )
  foreach ($pth in $paths) {
    if (Test-Path $pth) {
      Remove-Item -LiteralPath $pth -Recurse -Force -ErrorAction SilentlyContinue
      W ("  {0} removed={1}" -f $pth, (-not (Test-Path $pth)))
    }
  }
}

# ---- 结果 ----
W "--- 清理后仍存在的 Python 3.11.9 ARP ---"
foreach ($a in $arp) {
  foreach ($k in Get-ChildItem $a.Path -ErrorAction SilentlyContinue) {
    $p = Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue
    if ($p.DisplayName -like 'Python 3.11.9*') { W ("  剩余: " + $p.DisplayName) }
  }
}
W "=== done $(Get-Date -Format o) ==="
