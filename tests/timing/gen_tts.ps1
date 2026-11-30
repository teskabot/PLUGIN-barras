# Synthesizes the test lyrics with the Windows Spanish voice (Helena, es-ES) as raw 16 kHz mono
# PCM, plus the position of every word. make_tests.py turns this into test WAVs with known
# word onsets.
#
#   powershell -ExecutionPolicy Bypass -File tests/timing/gen_tts.ps1 [outDir]

param([string]$OutDir = "build/timing/tts")

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path

Add-Type -AssemblyName System.Speech
Add-Type -ReferencedAssemblies System.Speech -TypeDefinition @"
using System;
using System.IO;
using System.Text;
using System.Speech.Synthesis;
using System.Speech.AudioFormat;

public static class Tts
{
    // Writes <path>.raw (16 kHz mono s16) and returns "word<TAB>ms" lines for every word.
    public static string Render (string text, int rate, string path)
    {
        var sb = new StringBuilder();
        using (var s = new SpeechSynthesizer())
        using (var ms = new MemoryStream())
        {
            s.SelectVoice ("Microsoft Helena Desktop");
            s.Rate = rate;
            s.SetOutputToAudioStream (ms, new SpeechAudioFormatInfo (16000, AudioBitsPerSample.Sixteen, AudioChannel.Mono));
            s.SpeakProgress += (o, e) => sb.Append (e.Text).Append ('\t').Append ((long) e.AudioPosition.TotalMilliseconds).Append ('\n');
            s.Speak (text);
            File.WriteAllBytes (path + ".raw", ms.ToArray());
        }
        return sb.ToString();
    }
}
"@

$lines = Get-Content (Join-Path $PSScriptRoot "lyrics.txt") -Encoding UTF8 | Where-Object { $_.Trim() -ne "" }

foreach ($rate in 2, 5)
{
    for ($i = 0; $i -lt $lines.Count; $i++)
    {
        # Whole line, natural prosody, with the engine's word positions.
        $words = [Tts]::Render($lines[$i], $rate, (Join-Path $OutDir "line_r$($rate)_$i"))
        [IO.File]::WriteAllText((Join-Path $OutDir "line_r$($rate)_$i.tsv"), $words, [Text.Encoding]::UTF8)

        # Every word on its own, to place it on a rhythmic grid.
        $j = 0
        foreach ($w in ($lines[$i] -replace '[,.;:!?¿¡]', '').Split(' ', [StringSplitOptions]::RemoveEmptyEntries))
        {
            [void][Tts]::Render($w, $rate, (Join-Path $OutDir "word_r$($rate)_$($i)_$j"))
            [IO.File]::WriteAllText((Join-Path $OutDir "word_r$($rate)_$($i)_$j.txt"), $w, [Text.Encoding]::UTF8)
            $j++
        }
    }
}
Write-Host "listo: $OutDir"
