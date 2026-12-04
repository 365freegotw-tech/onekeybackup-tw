# Build against Microsoft's .NET Framework 4.0 reference assemblies, even on .NET 4.8.
param([Parameter(Mandatory=$true)][string]$ReferencePath)
$ErrorActionPreference='Stop'
$here=Split-Path -Parent $MyInvocation.MyCommand.Path
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
$refs=@('mscorlib','System','System.Core','System.Xml','System.Drawing','System.Windows.Forms','System.Runtime.Serialization')|ForEach-Object{"/reference:"+(Join-Path $ReferencePath ($_ + '.dll'))}
& $csc /nologo /noconfig /codepage:65001 /warnaserror+ /target:winexe /platform:anycpu /optimize+ /nostdlib+ "/out:$here\OneKeyBackup.GUI.exe" "/win32manifest:$here\app.manifest" $refs "$here\Program.cs"
if($LASTEXITCODE -ne 0){throw 'Build failed'}
