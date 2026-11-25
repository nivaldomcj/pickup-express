' get.vbs <url> <file> — download over plain HTTP on XP (no TLS 1.2 there).
' Used with a LAN web server on the Mac: python3 -m http.server 8000 --bind <mac-ip>
Set x = CreateObject("MSXML2.ServerXMLHTTP")
x.Open "GET", WScript.Arguments(0), False
x.Send
WScript.Echo x.Status
If x.Status <> 200 Then WScript.Quit 1
Set s = CreateObject("ADODB.Stream")
s.Type = 1
s.Open
s.Write x.ResponseBody
s.SaveToFile WScript.Arguments(1), 2
WScript.Echo "saved"
