' b64dec.vbs <in.b64> <out>: decode a base64 text file to a binary file (XP:
' MSXML's bin.base64 and ADODB.Stream). tools/docker/winbuild.sh sends the
' Windows programs this way: the Mac's antivirus blocks the built files
' themselves, not their base64 text.
Set args = WScript.Arguments
Set fso = CreateObject("Scripting.FileSystemObject")
text = fso.OpenTextFile(args(0), 1).ReadAll
Set doc = CreateObject("MSXML2.DOMDocument")
Set node = doc.createElement("b64")
node.dataType = "bin.base64"
node.text = Replace(Replace(text, vbCr, ""), vbLf, "")
Set st = CreateObject("ADODB.Stream")
st.Type = 1
st.Open
st.Write node.nodeTypedValue
st.SaveToFile args(1), 2
st.Close
WScript.Echo "decoded " & args(1) & " (" & LenB(node.nodeTypedValue) & " bytes)"
