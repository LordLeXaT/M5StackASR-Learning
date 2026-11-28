# Baut eine voice.bin, in der KEIN chinesischer Prompt mehr enthalten ist.
# Erreichbare Ansagen -> englisches TTS (Zira), alles andere -> Stille.
$ErrorActionPreference = "Stop"
$root  = "E:\Working\AI_Modul_ASR"
$work  = "$root\voice_work\all_en"
$lame  = "E:\Working\AI_Modul_ASR\ci130x_sdk\tools\lame.exe"
$src   = "$root\voice_work\out3\out3.bin"
$dst   = "$root\voice_work\all_en\voice_en_all.bin"
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory -Path "$work\wav" -Force | Out-Null
New-Item -ItemType Directory -Path "$work\mp3" -Force | Out-Null

# ---- englische Texte fuer alle von dieser Firmware erreichbaren Ansagen ----
$txt = @{}
$txt['0']    = "Hello. I am ready."
$txt['1']    = "Standing by."
$txt['2']    = "I'm here."
$txt['3']    = "Louder."
$txt['4']    = "Quieter."
$txt['5']    = "Maximum volume."
$txt['6']    = "Minimum volume."
$txt['7']    = "Light on."
$txt['8']    = "Light off."
$txt['9']    = "Brighter."
$txt['10']   = "Dimmer."
$txt['11']   = "Already at maximum."
$txt['12']   = "Already at minimum."
$txt['13']   = "Please say a command."
$txt['14']   = "Done."
$txt['15']   = "OK"
$txt['199']  = "Next."
$txt['200']  = "Please say"
$txt['201']  = "Deleted"
$txt['202']  = "please speak now"
$txt['203']  = "Learning mode ended."
$txt['204']  = "Delete mode."
$txt['205']  = "Deleted"
$txt['206']  = "Deleted"
$txt['207']  = "Delete mode ended."
$txt['208']  = "Everything deleted."
$txt['210']  = "Failed."
$txt['211']  = "Success."
$txt['212']  = "Memory is full."
$txt['213']  = "Deleted."
$txt['217']  = "Learning complete."
$txt['218']  = "Failed."
$txt['219']  = "I'm here."
$txt['300']  = "the wake word"
$txt['301']  = "the command"
$txt['303']  = "Learning mode ended."
$txt['304']  = "Which one should I delete: the wake word or the command?"
$txt['307']  = "Delete mode ended."
$txt['308']  = "Everything deleted."
$txt['309']  = "Success."
$txt['310']  = "Failed."
$txt['311']  = "Registered."
$txt['312']  = "Memory is full."
$txt['313']  = "Deleted."
$txt['314']  = "Delete failed."
$txt['315']  = "Deleting."
$txt['316']  = "Not found."
$txt['317']  = "Learning complete."
$txt['318']  = "Learning mode ended."
$txt['403']  = "Great."
$txt['404']  = "Please say it again."
$txt['405']  = "That was too short."
$txt['500']  = ""
$txt['1001'] = "Slot 1. Please speak now."
$txt['1002'] = "Slot 2. Please speak now."
$txt['1003'] = "Slot 3. Please speak now."
$txt['1004'] = "Slot 4. Please speak now."
$txt['1005'] = "Slot 5. Please speak now."
$txt['1006'] = "Slot 6. Please speak now."
$txt['1007'] = "Slot 7. Please speak now."
$txt['1008'] = "Slot 8. Please speak now."
$txt['1010'] = "That conflicts. Please choose another word."

# ---- Wunsch: nur "OK" und "I'm here" als Ton, alles andere stumm ----
$txt = @{}
$txt['15']  = "OK"
$txt['219'] = "I'm here."

# ---- Original-voice.bin einlesen (Tabelle + Daten) ----
$b = [System.IO.File]::ReadAllBytes($src)
$n = [BitConverter]::ToUInt16($b,0)
$entries = @()
for ($i=0; $i -lt $n; $i++) {
  $o = 2 + $i*10
  $entries += [pscustomobject]@{
    id     = [BitConverter]::ToUInt16($b,$o)
    offset = [BitConverter]::ToUInt32($b,$o+2)
    size   = [BitConverter]::ToUInt32($b,$o+6)
  }
}
"Original: $n Eintraege"

# ---- CI-Header-Bauer (30 Bytes, wie SDK-Format) ----
function CiHeader([int]$mp3Len) {
  $h = New-Object byte[] 30
  [System.Text.Encoding]::ASCII.GetBytes("ID3") | ForEach-Object -Begin {$i=0} -Process { $h[$i++] = $_ }
  $h[3]=0x03; $h[4]=0x00; $h[5]=0x00
  $be = [BitConverter]::GetBytes([uint32]30); [Array]::Reverse($be); [Array]::Copy($be,0,$h,6,4)
  [System.Text.Encoding]::ASCII.GetBytes("PRIV") | ForEach-Object -Begin {$i=10} -Process { $h[$i++] = $_ }
  $be2 = [BitConverter]::GetBytes([uint32]10); [Array]::Reverse($be2); [Array]::Copy($be2,0,$h,14,4)
  $h[18]=0; $h[19]=0
  [System.Text.Encoding]::ASCII.GetBytes("CI") | ForEach-Object -Begin {$i=20} -Process { $h[$i++] = $_ }
  $fs = [BitConverter]::GetBytes([uint32](30+$mp3Len)); [Array]::Copy($fs,0,$h,22,4)
  $ps = [BitConverter]::GetBytes([uint32]($mp3Len*8));  [Array]::Copy($ps,0,$h,26,4)
  return ,$h
}

# ---- Stille-WAV (120 ms) als Vorlage ----
$silWav = "$work\silence.wav"
$sr=16000; $ms=120; $samples=[int]($sr*$ms/1000)
$fs2 = [System.IO.File]::Create($silWav)
$bw = New-Object System.IO.BinaryWriter($fs2)
$bw.Write([char[]]"RIFF"); $bw.Write([uint32](36+$samples*2)); $bw.Write([char[]]"WAVE")
$bw.Write([char[]]"fmt "); $bw.Write([uint32]16); $bw.Write([uint16]1); $bw.Write([uint16]1)
$bw.Write([uint32]$sr); $bw.Write([uint32]($sr*2)); $bw.Write([uint16]2); $bw.Write([uint16]16)
$bw.Write([char[]]"data"); $bw.Write([uint32]($samples*2))
$bw.Write((New-Object byte[] ($samples*2)))
$bw.Flush(); $fs2.Close()
$silMp3 = "$work\silence.mp3"
& $lame --quiet --cbr -b 16 -m mono $silWav $silMp3 | Out-Null
$silBytes = [System.IO.File]::ReadAllBytes($silMp3)
"Stille-MP3: $($silBytes.Length) B"

# ---- TTS-Erzeuger ----
Add-Type -AssemblyName System.Speech
$tts = New-Object System.Speech.Synthesis.SpeechSynthesizer
$tts.SelectVoice("Microsoft Zira Desktop") | Out-Null
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(16000,[System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,[System.Speech.AudioFormat.AudioChannel]::Mono)

function Make-English([string]$id,[string]$text) {
  $wav = "$work\wav\$id.wav"; $mp3 = "$work\mp3\$id.mp3"
  $tts.SetOutputToWaveFile($wav,$fmt)
  $tts.Speak($text)
  $tts.SetOutputToNull()
  & $lame --quiet --cbr -b 16 -m mono $wav $mp3 | Out-Null
  return [System.IO.File]::ReadAllBytes($mp3)
}

# ---- neue Audio-Bytes pro ID bestimmen ----
$audio = @{}
$made = 0
foreach ($e in $entries) {
  $key = [string]$e.id
  if ($txt.ContainsKey($key)) {
    if ([string]::IsNullOrEmpty($txt[$key])) { $audio[$e.id] = $silBytes }
    else { $audio[$e.id] = Make-English $key $txt[$key]; $made++ }
  } else {
    $audio[$e.id] = $silBytes
  }
}
"TTS erzeugt: $made"

# ---- CI-Header (30 B) vor jede MP3 setzen ----
foreach ($k in @($audio.Keys)) {
  $mp3 = $audio[$k]
  $h = CiHeader $mp3.Length
  $comb = New-Object byte[] (30 + $mp3.Length)
  [Array]::Copy($h,0,$comb,0,30)
  [Array]::Copy($mp3,0,$comb,30,$mp3.Length)
  $audio[$k] = $comb
}

# ---- voice.bin neu zusammenbauen ----
$sorted = $entries | Sort-Object id
$count  = $sorted.Count
$tabEnd = 2 + $count*10
$dataStart = [int]([Math]::Ceiling(($tabEnd + 4) / 4) * 4)

$ms2 = New-Object System.IO.MemoryStream
$bw2 = New-Object System.IO.BinaryWriter($ms2)
# Padding bis dataStart, Tabelle schreiben wir danach an den Anfang
$pad = New-Object byte[] $dataStart
$bw2.Write($pad)
$offsets = @()
foreach ($e in $sorted) {
  $offsets += @{ id = $e.id; off = $ms2.Position; size = $audio[$e.id].Length }
  $bw2.Write($audio[$e.id])
}
$total = $ms2.Position
$bw2.Flush()
$all = $ms2.ToArray()
$bw2.Close(); $ms2.Close()

# Kopf: Anzahl + Eintraege
$cnt = [BitConverter]::GetBytes([uint16]$count)
[Array]::Copy($cnt,0,$all,0,2)
$p = 2
foreach ($o in $offsets) {
  [Array]::Copy([BitConverter]::GetBytes([uint16]$o.id),  0,$all,$p,2)
  [Array]::Copy([BitConverter]::GetBytes([uint32]$o.off), 0,$all,$p+2,4)
  [Array]::Copy([BitConverter]::GetBytes([uint32]$o.size),0,$all,$p+6,4)
  $p += 10
}
[System.IO.File]::WriteAllBytes($dst,$all)
"NEU: $total B, $count Eintraege, Daten ab $dataStart"
