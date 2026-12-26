// Made by make_voice_rules.py from lro_film.py - do not edit. Licence as lro_film.hpp.
#pragma once
namespace lrofilm {
static const char* const VOICE_RULES =
R"LRO(S	\u2212	-
S	\u00B1	 plus or minus 
S	\u00D7	 times 
S	\u00B7	 
S	\u2248	 about 
S	\u03C3	 sigma
S	\u03BB	lambda
S	\u2019	'
S	(?<=\d)\s*[\u2013]\s*(?=\d)	 to 
S	(^|[\s(])-(?=\d)	${1}minus 
S	\bV(\d+\.\d+)\b	version ${1}
S	(?<=\d)\s?km/s\b	 kilometres per second
S	(?<=\d)\s?m/s\b	 metres per second
S	(?<=\d)\s?mph\b	 miles per hour
S	(?<=\d)\s?g/cm(?:2|\u00B2)	 grams per square centimetre
S	(?<=\d)\s?W/m(?:2|\u00B2)	 watts per square metre
S	\s?(?:/|per )cm(?:3|\u00B3)	 per cubic centimetre
S	(?<=\d)\s?GHz\b	 gigahertz
S	(?<=\d)\s?MHz\b	 megahertz
S	(?<=\d)\s?kHz\b	 kilohertz
S	(?<=\d)\s?Hz\b	 hertz
S	(?<=\d)\s?dBm\b	 dBm
S	(?<=\d)\s?dBi\b	 dBi
S	(?<=\d)\s?dB\b	 decibels
S	\s?\u00B0C\b	 degrees Celsius
S	\s?\u00B0	 degrees
S	(?<=\d)\s?kpc\b	 kiloparsecs
S	(?<=\d)\s?hPa\b	 hectopascals
S	(?<=\d)\s?nT\b	 nanotesla
S	(?<=\d)\s?(?:\u00B5|\u03BC)s\b	 microseconds
S	(?<=\d)\s?ms\b	 milliseconds
S	(?<=\d)\s?ns\b	 nanoseconds
S	(?<=\d)\s?(?:\u00B5|\u03BC)V\b	 microvolts
S	(?<=\d)\s?mV\b	 millivolts
S	(?<=\d)\s?nm\b	 nanometres
S	(?<=\d)\s?mm\b	 millimetres
S	(?<=\d)\s?cm\b	 centimetres
S	(?<=\d)\s?km\b	 kilometres
S	(?<=\d)\s?MeV\b	 mega electron volts
S	(?<=\d)\s?GeV\b	 giga electron volts
S	(?<=\d)\s?kyr\b	 thousand years
S	(?<=\d) K\b(?!\w)	 kelvin
S	\b1 (kilometre|metre|megahertz|kilohertz|hertz|gigahertz|decibel|degree|microsecond|millisecond|nanosecond|kiloparsec|hectopascal|millimetre|centimetre|nanometre)s\b	1 ${1}
S	\bFFT\b	F F T
S	\bFFTs\b	F F Ts
S	\bSDR\b	S D R
S	\bSDRs\b	S D Rs
S	\bRDS\b	R D S
S	\bVNA\b	V N A
S	\bVNAs\b	V N As
S	\bSWR\b	S W R
S	\bVSWR\b	V S W R
S	\bLSR\b	L S R
S	\bUTC\b	U T C
S	\bGRC\b	G R C
S	\bCSV\b	C S V
S	\bRFI\b	R F I
S	\bVLF\b	V L F
S	\bELF\b	E L F
S	\bFITS\b	F I T S
S	\bUSB\b	U S B
S	\bGPS\b	G P S
S	\bFWHM\b	F W H M
S	\bRMS\b	R M S
S	\bSNR\b	S N R
S	\bAGC\b	A G C
S	\bADC\b	A D C
S	\bHF\b	H F
S	\bVHF\b	V H F
S	\bUHF\b	U H F
S	\bAM\b	A M
S	\bFM\b	F M
S	\bCW\b	C W
S	\bLO\b	L O
S	\bML\b	M L
S	\bAI\b	A I
S	\bPC\b	P C
S	\bUK\b	U K
S	\bUSA\b	U S A
S	\bUS\b	U S
S	\bCPU\b	C P U
S	\bGUI\b	G U I
S	\bNVIS\b	N V I S
S	\bMPX\b	M P X
S	\bQRSS\b	Q R S S
S	\bPNG\b	P N G
S	\bIQ\b	I Q
S	\b40,000\b	forty thousand
S	\b4([1-9]),000\b	forty ${1} thousand
S	\b4([1-9]),0(\d\d)\b	forty ${1} thousand and ${2}
S	\b4([1-9]),([1-9]\d\d)\b	forty ${1} thousand ${2}
S	\s+	 
I	\bEinstein's\b	\u02C8a\u026Ansta\u026Anz
I	\bEinstein\b	\u02C8a\u026Ansta\u026An
I	\bSIDs\b	s\u026Adz
I	\bSID\b	s\u026Ad
I	\bPtarmigan\b	\u02C8t\u0251\u02D0m\u026A\u0261\u0259n
I	\bPerseids\b	\u02C8p\u025C\u02D0si\u02D0\u026Adz
I	\bdipoles\b	\u02C8da\u026Ap\u0259\u028Alz
I	\b[Mm]egahertz\b	\u02C8m\u025B\u0261\u0259h\u025C\u02D0ts
I	\b[Kk]ilohertz\b	\u02C8k\u026Al\u0259\u028Ah\u025C\u02D0ts
I	\bGNU\b	\u0261nu\u02D0
I	\b[Ff]lowgraph\b	\u02C8fl\u0259\u028A\u0261\u0279\u0251\u02D0f
I	\b[Ff]lowgraphs\b	\u02C8fl\u0259\u028A\u0261\u0279\u0251\u02D0fs
I	\b[Mm]uon\b	\u02C8mju\u02D0\u0252n
I	\b[Mm]uons\b	\u02C8mju\u02D0\u0252nz
I	\bPicoMuon\b	\u02C8pi\u02D0k\u0259\u028Amju\u02D0\u0252n
I	\bPico\b	\u02C8pi\u02D0k\u0259\u028A
I	\bUKRAA\b	\u02CCju\u02D0.ke\u026A.\u0251\u02D0\u0279.e\u026A.\u02C8e\u026A
I	\b[Pp]ions\b	\u02C8pa\u026A\u0252nz
I	\b[Dd]ipole\b	\u02C8da\u026Ap\u0259\u028Al
I	\b[Uu]sed\b(?! to (?:be|have)\b)	ju\u02D0zd
I	\b[Ll]earned\b	l\u025C\u02D0nd
I	\b[Rr]ow\b	\u0279\u0259\u028A
I	\b[Uu]ses\b	\u02C8ju\u02D0z\u026Az
I	\b[Ii]nterferometry\b	\u02CC\u026Ant\u0259f\u0259\u02C8\u0279\u0252m\u026At\u0279\u026A
I	\b[Rr]eflectometry\b	\u02CC\u0279i\u02D0fl\u025Bk\u02C8t\u0252m\u026At\u0279\u026A
I	\b[Rr]adiometer\b	\u02CC\u0279e\u026Ad\u026A\u02C8\u0252m\u026At\u0259
I	\b[Mm]agnetometer\b	\u02CCm\u00E6\u0261n\u026A\u02C8t\u0252m\u026At\u0259
I	\b[Pp]eriodogram\b	\u02CCp\u026A\u0259\u0279\u026A\u02C8\u0252d\u0259\u0261\u0279\u00E6m
I	\b[Hh]ectopascals\b	\u02C8h\u025Bkt\u0259\u028Ap\u00E6sk\u0259lz
I	\b[Hh]ectopascal\b	\u02C8h\u025Bkt\u0259\u028Ap\u00E6sk\u0259l
I	\b[Mm]illiseconds\b	\u02C8m\u026Al\u026As\u025Bk\u0259ndz
I	\b[Mm]icroseconds\b	\u02C8ma\u026Ak\u0279\u0259\u028As\u025Bk\u0259ndz
I	\b[Nn]anometres\b	\u02C8n\u00E6n\u0259\u028Ami\u02D0t\u0259z
I	\b[Kk]iloparsecs\b	\u02C8k\u026Al\u0259\u028Ap\u0251\u02D0s\u025Bks
I	\b[Kk]iloparsec\b	\u02C8k\u026Al\u0259\u028Ap\u0251\u02D0s\u025Bk
I	\b[Pp]arsecs\b	\u02C8p\u0251\u02D0s\u025Bks
I	\bFourier\b	\u02C8f\u028A\u0279\u026Ae\u026A
I	\bPoisson\b	\u02C8pw\u0251\u02D0s\u0252n
I	\bLandau\b	\u02C8l\u00E6nda\u028A
I	\bGumbel\b	\u02C8\u0261\u028Cmb\u0259l
I	\bDicke\b	\u02C8d\u026Ak\u026A
I	\bNan\u00E7ay\b	\u02C8n\u0252nse\u026A
I	\bCassiopeia\b	\u02CCk\u00E6s\u026A\u0259\u02C8pi\u02D0\u0259
I	\bSagittarius\b	\u02CCs\u00E6d\u0292\u026A\u02C8t\u025B\u0259\u0279\u026A\u0259s
I	\bStellarium\b	st\u025B\u02C8l\u025B\u0259\u0279\u026A\u0259m
I	\b[Aa]stropy\b	\u02C8\u00E6st\u0279\u0259\u028Apa\u026A
I	\bPyTorch\b	\u02C8pa\u026At\u0254\u02D0t\u0283
I	\bNOAA's\b	\u02C8n\u0259\u028A\u0259z
I	\bNOAA\b(?!')	\u02C8n\u0259\u028A\u0259
I	\bSuperSID\b	\u02C8su\u02D0p\u0259s\u026Ad
I	\b[Gg]eostationary\b	\u02CCd\u0292i\u02D0\u0259\u028A\u02C8ste\u026A\u0283\u0259n\u0279\u026A
I	\b[Ll]aboratory\b	l\u0259\u02C8b\u0252\u0279\u0259t\u0279\u026A
I	\b[Pp]lugin\b	\u02C8pl\u028C\u0261\u026An
I	\b[Pp]assband\b	\u02C8p\u0251\u02D0sb\u00E6nd
I	\b[Bb]andpass\b	\u02C8b\u00E6ndp\u0251\u02D0s
I	\b[Dd]emodulate\b	di\u02D0\u02C8m\u0252dj\u028Ale\u026At
I	\b[Rr]ecombine\b	\u02CC\u0279i\u02D0k\u0259m\u02C8ba\u026An
I	\b[Rr]ecombination\b	\u02CC\u0279i\u02D0k\u0252mb\u026A\u02C8ne\u026A\u0283\u0259n
I	\b[Mm]asers\b	\u02C8me\u026Az\u0259z
I	\bH ?I\b	\u02CCe\u026At\u0283\u02C8w\u028Cn
I	\bIF\b	a\u026A\u02C8\u025Bf
I	\bezRA\b	\u02CCi\u02D0z\u026A\u0251\u02D0\u0279\u02C8e\u026A
I	\bezCon\b(?!')	\u02C8i\u02D0z\u026Ak\u0252n
I	\bezCol\b	\u02C8i\u02D0z\u026Ak\u0252l
I	\bezSky\b	\u02C8i\u02D0z\u026Aska\u026A
I	\bezGal\b	\u02C8i\u02D0z\u026A\u0261\u00E6l
I	\bezGLon\b	\u02CCi\u02D0z\u026Ad\u0292i\u02D0\u02C8l\u0252n
I	\bezPlot\b	\u02C8i\u02D0z\u026Apl\u0252t
I	\bezFix\b	\u02C8i\u02D0z\u026Af\u026Aks
I	\bSun(?=\.)	s\u028Cn
I	\b[Vv]ersion\b	\u02C8v\u025C\u02D0\u0283\u0259n
I	\b(?<!first )(?<!the )(?<!The )(?<!of )(?<!in )(?<!no )(?<!its )[Uu]se\b	ju\u02D0z
I	\bseparate\b(?! (?:nearby|gas|them|close|the))	\u02C8s\u025Bp\u0279\u0259t
I	\b[Ss]urvey\b	\u02C8s\u025C\u02D0ve\u026A
I	\b[Ss]urveys\b	\u02C8s\u025C\u02D0ve\u026Az
I	\b[Ss]egments\b	\u02C8s\u025B\u0261m\u0259nts
I	\b[Cc]ontrast\b	\u02C8k\u0252nt\u0279\u0251\u02D0st
I	\b[Cc]onvert\b	k\u0259n\u02C8v\u025C\u02D0t
I	\b[Aa]pproximate\b	\u0259\u02C8p\u0279\u0252ks\u026Am\u0259t
I	\b[Pp]ixels\b	\u02C8p\u026Ak.s\u0259lz
I	\b[Pp]ixel\b	\u02C8p\u026Ak.s\u0259l
I	\b[Rr]eanalysis\b	\u02CC\u0279i\u02D0.\u0259.\u02C8n\u00E6l.\u0259.s\u026As
I	\b[Uu]nderstood\b	\u02CC\u028Cn.d\u0259.\u02C8st\u028Ad
I	\b[Dd]eclination\b	\u02CCd\u025Bk.l\u026A.\u02C8ne\u026A.\u0283\u0259n
I	\b[Aa]bsent\b	\u02C8\u00E6b.s\u0259nt
I	\b[Ww]avelengths\b	\u02C8we\u026Av.l\u025B\u014B\u03B8s
I	\b[Ww]avelength\b	\u02C8we\u026Av.l\u025B\u014B\u03B8
I	\b[Ss]idebands\b	\u02C8sa\u026Ad.b\u00E6ndz
I	\b[Ss]ideband\b	\u02C8sa\u026Ad.b\u00E6nd
I	\b[Nn]arrowband\b	\u02C8n\u00E6.\u0279\u0259\u028A.b\u00E6nd
I	\b[Oo]utliers\b	\u02C8a\u028At.la\u026A.\u0259z
I	\b[Ss]teerable\b	\u02C8st\u026A\u0259.\u0279\u0259.b\u0259l
I	\bforty\b	\u02C8f\u0254\u02D0ti\u02D0
I	\blives\b(?= (?:in|up|on|near|at|for|only|there|among)\b)	l\u026Avz
I	\bclose\b(?= to\b| together\b| by\b|,|\.)	kl\u0259\u028As
)LRO";
static const char* const VOICE_SCRIPT =
R"LRO(param([string]$Dir)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null = [Windows.Media.SpeechSynthesis.SpeechSynthesizer, Windows.Media.SpeechSynthesis, ContentType = WindowsRuntime]
$null = [Windows.Storage.Streams.DataReader, Windows.Storage.Streams, ContentType = WindowsRuntime]
$asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Await($op, [Type]$t) { $k = $asTask.MakeGenericMethod($t).Invoke($null, @($op)); $k.Wait() | Out-Null; $k.Result }
$syn = New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
$all = @([Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices)
function Pick([string]$gender, [string[]]$names) {
  foreach ($n in $names) { $v = $all | Where-Object { $_.DisplayName -eq $n } | Select-Object -First 1; if ($v) { return $v } }
  foreach ($l in 'en-GB*', 'en-IE*', 'en-AU*', 'en*', '*') { $v = $all | Where-Object { "$($_.Gender)" -eq $gender -and $_.Language -like $l } | Select-Object -First 1; if ($v) { return $v } }
  return $syn.Voice }
$voice = @{ f = (Pick 'Female' @('Microsoft Hazel', 'Microsoft Susan')); m = (Pick 'Male' @('Microsoft George', 'Microsoft Ryan')) }
[IO.File]::WriteAllText((Join-Path $Dir 'voices.txt'), $voice.f.DisplayName + '|' + $voice.m.DisplayName)
$rules = Get-Content -Encoding UTF8 (Join-Path $Dir 'rules.txt') | Where-Object { $_ } | ForEach-Object { $q = $_.Split("`t"); [pscustomobject]@{ k = $q[0]; r = New-Object regex($q[1]); t = [regex]::Unescape($q[2]) } }
$subst = @($rules | Where-Object { $_.k -eq 'S' }); $ipa = @($rules | Where-Object { $_.k -eq 'I' }); $rate = @{ f = '-1%'; m = '-6%' }
function Ssml([string]$x, [string]$who) {
  foreach ($q in $subst) { $x = $q.r.Replace($x, $q.t) }
  $x = $x.Trim().Replace('&', '&amp;').Replace('<', '&lt;').Replace('>', '&gt;')
  foreach ($q in $ipa) { if ($q.r.IsMatch($x)) { $n = "<phoneme alphabet='ipa' ph='" + $q.t + "'>" + '$0</phoneme>'; $x = -join ([regex]::Split($x, '(<phoneme.*?</phoneme>)') | ForEach-Object { if ($_.StartsWith('<phoneme')) { $_ } else { $q.r.Replace($_, $n) } }) } }
  "<prosody rate='" + $rate[$who] + "'>" + $x + '</prosody>' }
foreach ($line in (Get-Content -Encoding UTF8 (Join-Path $Dir 'say.txt') | Where-Object { $_ })) {
  $p = $line.Split("`t"); $f = Join-Path $Dir ($p[0] + '.wav'); if (Test-Path $f) { continue }
  $syn.Voice = $voice[$p[1]]; $s = Ssml $p[2] $p[1]; if ($syn.Voice.Language -notlike 'en*') { $s = $s -replace '</?phoneme[^>]*>', '' }
  $x = "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='$($syn.Voice.Language)'>" + $s + '</speak>'
  $st = Await ($syn.SynthesizeSsmlToStreamAsync($x)) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream]); $n = [uint32]$st.Size
  $rd = New-Object Windows.Storage.Streams.DataReader($st.GetInputStreamAt(0)); Await ($rd.LoadAsync($n)) ([uint32]) | Out-Null
  $b = New-Object byte[] $n; $rd.ReadBytes($b); [IO.File]::WriteAllBytes($f + '.part', $b); $rd.Dispose(); $st.Dispose(); Move-Item ($f + '.part') $f }
[IO.File]::WriteAllText((Join-Path $Dir 'said.ok'), 'ok')
)LRO";
}
