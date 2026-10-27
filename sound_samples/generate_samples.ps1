param(
  [string]$OutputDirectory = $PSScriptRoot
)

$sampleRate = 44100

function New-ToneSamples {
  param(
    [double]$Frequency,
    [double]$DurationMilliseconds,
    [double]$Volume,
    [double]$SecondHarmonic = 0.0
  )

  $sampleCount = [Math]::Max(1, [int][Math]::Round($sampleRate * $DurationMilliseconds / 1000.0))
  $attackSamples = [Math]::Max(1, [int][Math]::Round($sampleRate * 0.003))
  $releaseSamples = [Math]::Max(1, [int][Math]::Round($sampleRate * 0.008))
  $samples = [int16[]]::new($sampleCount)

  for ($index = 0; $index -lt $sampleCount; $index++) {
    $time = $index / [double]$sampleRate

    if ($index -lt $attackSamples) {
      $envelope = 0.5 - 0.5 * [Math]::Cos([Math]::PI * $index / $attackSamples)
    }
    elseif ($index -ge $sampleCount - $releaseSamples) {
      $remaining = $sampleCount - 1 - $index
      $envelope = 0.5 - 0.5 * [Math]::Cos([Math]::PI * $remaining / $releaseSamples)
    }
    else {
      $envelope = 1.0
    }

    $fundamental = [Math]::Sin(2.0 * [Math]::PI * $Frequency * $time)
    $harmonic = [Math]::Sin(4.0 * [Math]::PI * $Frequency * $time)
    $value = ($fundamental + $SecondHarmonic * $harmonic) / (1.0 + $SecondHarmonic)
    $samples[$index] = [int16][Math]::Round(32767.0 * $Volume * $envelope * $value)
  }

  return $samples
}

function Write-WaveFile {
  param(
    [string]$Path,
    [int16[]]$Samples
  )

  $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Create)
  try {
    $writer = [System.IO.BinaryWriter]::new($stream)
    try {
      $dataSize = $Samples.Length * 2
      $writer.Write([System.Text.Encoding]::ASCII.GetBytes('RIFF'))
      $writer.Write([int](36 + $dataSize))
      $writer.Write([System.Text.Encoding]::ASCII.GetBytes('WAVE'))
      $writer.Write([System.Text.Encoding]::ASCII.GetBytes('fmt '))
      $writer.Write([int]16)
      $writer.Write([int16]1)
      $writer.Write([int16]1)
      $writer.Write([int]$sampleRate)
      $writer.Write([int]($sampleRate * 2))
      $writer.Write([int16]2)
      $writer.Write([int16]16)
      $writer.Write([System.Text.Encoding]::ASCII.GetBytes('data'))
      $writer.Write([int]$dataSize)
      foreach ($sample in $Samples) {
        $writer.Write($sample)
      }
    }
    finally {
      $writer.Dispose()
    }
  }
  finally {
    $stream.Dispose()
  }
}

function New-PreviewSamples {
  param(
    [int16[]]$Tone,
    [int]$RepeatCount = 5,
    [int]$IntervalMilliseconds = 320
  )

  $intervalSamples = [int][Math]::Round($sampleRate * $IntervalMilliseconds / 1000.0)
  $totalSamples = $Tone.Length + ($RepeatCount - 1) * $intervalSamples
  $preview = [int16[]]::new($totalSamples)

  for ($repeat = 0; $repeat -lt $RepeatCount; $repeat++) {
    [Array]::Copy($Tone, 0, $preview, $repeat * $intervalSamples, $Tone.Length)
  }

  return $preview
}

New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null

$tones = @(
  @{ Name = '01_soft_tick';   Frequency = 880.0;  Duration = 32.0; Volume = 0.22; Harmonic = 0.05 },
  @{ Name = '02_bright_tick'; Frequency = 1280.0; Duration = 25.0; Volume = 0.20; Harmonic = 0.22 },
  @{ Name = '03_low_tick';    Frequency = 620.0;  Duration = 38.0; Volume = 0.24; Harmonic = 0.08 }
)

foreach ($tone in $tones) {
  $samples = New-ToneSamples `
    -Frequency $tone.Frequency `
    -DurationMilliseconds $tone.Duration `
    -Volume $tone.Volume `
    -SecondHarmonic $tone.Harmonic

  Write-WaveFile -Path (Join-Path $OutputDirectory ($tone.Name + '.wav')) -Samples $samples
  Write-WaveFile `
    -Path (Join-Path $OutputDirectory ($tone.Name + '_preview.wav')) `
    -Samples (New-PreviewSamples -Tone $samples)
}
