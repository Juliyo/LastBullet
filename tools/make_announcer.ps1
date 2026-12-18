# The two hosts of the contest, spoken by the Spanish voices that come with
# Windows (Pablo and Laura). Writes art/sounds/announcer/<line>.wav, mono.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/make_announcer.ps1
# The game adds the stadium public address on top when it loads them.
$ErrorActionPreference = 'Stop'
$out = Join-Path $PSScriptRoot '..\art\sounds\announcer'
New-Item -ItemType Directory -Force $out | Out-Null

Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null = [Windows.Media.SpeechSynthesis.SpeechSynthesizer, Windows.Media.SpeechSynthesis, ContentType = WindowsRuntime]
$null = [Windows.Storage.Streams.DataReader, Windows.Storage.Streams, ContentType = WindowsRuntime]
$asTask = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } | Select-Object -First 1
function Await($operation, [Type]$type) {
    $task = $asTask.MakeGenericMethod($type).Invoke($null, @($operation))
    $task.Wait(-1) | Out-Null
    $task.Result
}

$synth = New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
$voices = @{}
foreach ($v in [Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices) { $voices[$v.DisplayName] = $v }

# id, voice, words. Exclamations, fast and a little high: a show, not a lecture.
$lines = @(
    @('start',      'Pablo', '¡Bienvenidos a Distrito! ¡Que empiece el atraco!'),
    @('vault',      'Laura', '¡Caja fuerte localizada!'),
    @('opened',     'Pablo', '¡Han abierto la caja fuerte!'),
    @('taken',      'Laura', '¡El botín está en movimiento!'),
    @('dropped',    'Pablo', '¡Se les ha caído el botín!'),
    @('deposit',    'Laura', '¡Transferencia en marcha!'),
    @('stolen',     'Pablo', '¡Robo! ¡Les han quitado la transferencia!'),
    @('paid',       'Laura', '¡Y eso va directo al banco!'),
    @('wiped0',     'Pablo', '¡Escuadra cian, eliminada!'),
    @('wiped1',     'Pablo', '¡Escuadra naranja, eliminada!'),
    @('wiped2',     'Pablo', '¡Escuadra violeta, eliminada!'),
    @('show1',      'Laura', '¡Atención! ¡Baja gravedad!'),
    @('show2',      'Laura', '¡Cuidado arriba! ¡Lluvia de meteoros!'),
    @('show3',      'Laura', '¡Modo turbo activado!'),
    @('show4',      'Laura', '¡Edificios de papel! ¡Todo se rompe!'),
    @('show5',      'Laura', '¡Premio gordo! ¡La caja vale el doble!'),
    @('overtime',   'Pablo', '¡Tiempo añadido! ¡La última transferencia lo decide todo!'),
    @('minute',     'Laura', '¡Último minuto!'),
    @('win0',       'Pablo', '¡Victoria para la escuadra cian!'),
    @('win1',       'Pablo', '¡Victoria para la escuadra naranja!'),
    @('win2',       'Pablo', '¡Victoria para la escuadra violeta!'),
    @('double',     'Laura', '¡Doble baja!'),
    @('triple',     'Laura', '¡Triple baja!'),
    @('rampage',    'Pablo', '¡Imparable!'),
    @('revived',    'Laura', '¡Y vuelve a la pelea!')
)
foreach ($line in $lines) {
    $id, $who, $words = $line
    $voice = $voices.Keys | Where-Object { $_ -like "*$who*" } | Select-Object -First 1
    if (-not $voice) { throw "Missing Windows voice $who (Settings > Time and language > Speech)" }
    $synth.Voice = $voices[$voice]
    $pitch = if ($who -eq 'Pablo') { '+6%' } else { '+4%' }
    $ssml = "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='es-ES'>" +
            "<prosody rate='+14%' pitch='$pitch' volume='+20%'>$words</prosody></speak>"
    $stream = Await ($synth.SynthesizeSsmlToStreamAsync($ssml)) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream])
    $reader = New-Object Windows.Storage.Streams.DataReader($stream.GetInputStreamAt(0))
    $size = [uint32]$stream.Size
    Await ($reader.LoadAsync($size)) ([uint32]) | Out-Null
    $bytes = New-Object byte[] $size
    $reader.ReadBytes($bytes)
    [IO.File]::WriteAllBytes((Join-Path $out "$id.wav"), $bytes)
    Write-Host ("{0,-9} {1,-6} {2,7:N0} bytes  {3}" -f $id, $who, $size, $words)
}
