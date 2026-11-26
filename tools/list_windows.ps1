# Lists visible top-level windows (title, class, process, enabled or not).
# A disabled window with a "ding" on click is blocked by a modal dialog (class #32770) of the same process.
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class AmiwWin {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsHungAppWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
}
"@
$rows = New-Object System.Collections.ArrayList
$cb = [AmiwWin+EnumProc] {
    param($h, $l)
    if ([AmiwWin]::IsWindowVisible($h)) {
        $t = New-Object Text.StringBuilder 300
        $c = New-Object Text.StringBuilder 100
        [void][AmiwWin]::GetWindowText($h, $t, 300)
        [void][AmiwWin]::GetClassName($h, $c, 100)
        $procId = 0
        [void][AmiwWin]::GetWindowThreadProcessId($h, [ref]$procId)
        $name = ''
        try { $name = (Get-Process -Id $procId -ErrorAction Stop).ProcessName } catch {}
        $owner = [AmiwWin]::GetWindow($h, 4)
        if ($t.Length -gt 0 -or $c.ToString() -eq '#32770') {
            [void]$rows.Add([pscustomobject]@{
                Process = $name; Pid = $procId; Class = $c.ToString()
                Enabled = [AmiwWin]::IsWindowEnabled($h); Hung = [AmiwWin]::IsHungAppWindow($h)
                Owned = ($owner -ne [IntPtr]::Zero); Title = $t.ToString()
            })
        }
    }
    return $true
}
[void][AmiwWin]::EnumWindows($cb, [IntPtr]::Zero)
$rows | Sort-Object Process | Format-Table -AutoSize -Wrap | Out-String -Width 220
