' Create desktop shortcuts for the installed tools (name|target|working dir)
Set sh = CreateObject("WScript.Shell")
Set fs = CreateObject("Scripting.FileSystemObject")
desk = sh.SpecialFolders("Desktop")
items = Array( _
  "Bitvise SSH Server|C:\Program Files\Bitvise SSH Server\BssCtrl.exe", _
  "7-Zip|C:\Program Files\7-Zip\7zFM.exe", _
  "OllyDbg 1.10|C:\tools\ollydbg\OLLYDBG.EXE", _
  "x32dbg|C:\tools\x64dbg\release\x32\x32dbg.exe", _
  "Process Explorer|C:\tools\procexp\procexp.exe", _
  "Process Monitor|C:\tools\procmon\Procmon.exe", _
  "Dependency Walker|C:\tools\depends\depends.exe", _
  "API Monitor (32-bit)|C:\Program Files\rohitab.com\API Monitor\apimonitor-x86.exe", _
  "Virtual CloneDrive|C:\Program Files\Elaborate Bytes\VirtualCloneDrive\VCDPrefs.exe", _
  "Tools folder|C:\tools")
For Each it In items
  p = Split(it, "|")
  If fs.FileExists(p(1)) Or fs.FolderExists(p(1)) Then
    Set lnk = sh.CreateShortcut(desk & "\" & p(0) & ".lnk")
    lnk.TargetPath = p(1)
    If fs.FileExists(p(1)) Then lnk.WorkingDirectory = fs.GetParentFolderName(p(1))
    lnk.Save
    WScript.Echo "ok      " & p(0)
  Else
    WScript.Echo "MISSING " & p(0) & " -> " & p(1)
  End If
Next
