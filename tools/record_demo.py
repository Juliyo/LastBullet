"""Capture the in-engine demo at 60 fps, including its stereo soundtrack.

Use a Python 3 interpreter and an FFmpeg build with libx264 and AAC.
No screen capture, audio device, Python packages or intermediate frame files.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[1]
FLAGS = getattr(subprocess, "CREATE_NO_WINDOW", 0)
FPS = 60


def capture(args, output, folder):
    video = folder / "video.mp4"
    track = folder / "demo.wav"
    muxed = folder / "final.mp4"
    ffmpeg = [args.ffmpeg, "-hide_banner", "-loglevel", "error", "-y"]
    encoder = ffmpeg + [
        "-f", "rawvideo", "-pixel_format", "rgba", "-video_size", args.size,
        "-framerate", str(FPS), "-i", "pipe:0", "-an", "-c:v", "libx264",
        "-crf", "16", "-preset", "fast", "-pix_fmt", "yuv420p",
        "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
        "-vf", "scale=out_color_matrix=bt709", str(video),
    ]
    game = [str(args.game.resolve()), "--record-demo", "--map", args.map,
            "--size", args.size, "--shots", str(folder)]
    env = dict(os.environ, LASTBULLET_QUALITY=str(args.quality))
    env.pop("LASTBULLET_LOG", None)
    with subprocess.Popen(encoder, stdin=subprocess.PIPE, creationflags=FLAGS) as pipe:
        try:
            subprocess.run(game, stdout=pipe.stdin, env=env, check=True, creationflags=FLAGS)
        finally:
            pipe.stdin.close()
        if pipe.wait():
            raise RuntimeError("Falló la codificación de vídeo con FFmpeg")
    with wave.open(str(track), "rb") as audio:
        if audio.getframerate() != 44100 or audio.getnchannels() != 2 or not audio.getnframes():
            raise RuntimeError("Se esperaba una mezcla estéreo a 44,1 kHz")
        frames = round(audio.getnframes() * FPS / audio.getframerate())
    mux = ffmpeg + [
        "-i", str(video), "-i", str(track), "-map", "0:v", "-map", "1:a",
        "-c:v", "copy", "-c:a", "aac", "-b:a", "224k", "-movflags", "+faststart",
        "-progress", "pipe:1", str(muxed),
    ]
    result = subprocess.run(mux, check=True, stdout=subprocess.PIPE, creationflags=FLAGS)
    counts = re.findall(rb"^frame=\s*(\d+)", result.stdout, re.M)
    if not counts or int(counts[-1]) != frames:
        raise RuntimeError(f"El vídeo y la mezcla no coinciden. Se esperaban {frames} fotogramas")
    os.replace(muxed, output)
    print(f"{output}  {frames} fotogramas  {frames / FPS:.2f} s")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=ROOT / "build" / ("LastBullet.exe" if os.name == "nt" else "LastBullet"))
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--map", choices=["landing", "vertice", "distrito"], default="landing")
    parser.add_argument("--size", default="1920x1080")
    parser.add_argument("--quality", type=int, choices=range(4), default=3)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    if not args.game.is_file():
        parser.error(f"No existe {args.game}")
    if not re.fullmatch(r"\d+x\d+", args.size) or any(int(d) % 2 for d in args.size.split("x")):
        parser.error("Se necesitan dimensiones pares, p. ej. 1920x1080")
    output = (args.out or ROOT / "dist" / f"LastBullet-{args.map.title()}.mp4").resolve()
    if output.suffix.lower() != ".mp4":
        parser.error("La salida debe ser un archivo .mp4")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix="recording-") as directory:
        capture(args, output, Path(directory))


if __name__ == "__main__":
    main()
