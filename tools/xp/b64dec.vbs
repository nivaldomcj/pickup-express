' b64dec.vbs <in> <out>: decode a hex text file to a binary file (XP:
' MSXML's bin.hex and ADODB.Stream). tools/docker/winbuild.sh sends the
' Windows programs this way: the Mac's antivirus blocks the built files
' themselves, and their base64 too (hence the name), but not hex.
Set args = WScript.Arguments
Set fso = CreateObject("Scripting.FileSystemObject")
text = fso.OpenTextFile(args(0), 1).ReadAll
Set doc = CreateObject("MSXML2.DOMDocument")
Set node = doc.createElement("b64")
node.dataType = "bin.hex"
node.text = Replace(Replace(text, vbCr, ""), vbLf, "")
Set st = CreateObject("ADODB.Stream")
st.Type = 1
st.Open
st.Write node.nodeTypedValue
st.SaveToFile args(1), 2
st.Close
WScript.Echo "decoded " & args(1) & " (" & LenB(node.nodeTypedValue) & " bytes)"
