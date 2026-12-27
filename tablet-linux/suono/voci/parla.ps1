# Fa leggere le frasi inventate alle voci di Windows -> grezze\NNN_tipo.wav
$ErrorActionPreference='Stop'; $d=Split-Path $MyInvocation.MyCommand.Path; New-Item -ItemType Directory -Force "$d\grezze" | Out-Null
[void][Windows.Media.SpeechSynthesis.SpeechSynthesizer,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]; [void][Windows.Storage.Streams.DataReader,Windows.Storage.Streams,ContentType=WindowsRuntime]
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$as=([System.WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Wait-Op($o,$t){ $k=$as.MakeGenericMethod($t).Invoke($null,@($o)); $k.Wait(); $k.Result }
$s=New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer; $v=@([Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices | % { $_ }); $i=0
foreach($r in Get-Content "$d\frasi.txt" -Encoding UTF8){ $k,$t=$r.Split('|',2)
  foreach($j in 0,1){ $s.Voice=$v[($i+$j) % $v.Count]
    $x="<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='en-US'><prosody rate='$(@('+5%','+20%')[$j])' pitch='+15%'>$t</prosody></speak>"
    $st=Wait-Op ($s.SynthesizeSsmlToStreamAsync($x)) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream])
    $m=[System.IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($st); $f=[IO.File]::Create(("$d\grezze\{0:000}_{1:00}.wav" -f ($i*2+$j),[int]$k)); $m.CopyTo($f); $f.Close() }
  $i++ }
"$($i*2) file"
