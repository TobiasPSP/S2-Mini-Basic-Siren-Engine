import argparse
import hashlib
from pathlib import Path
import wave

parser = argparse.ArgumentParser(description="Embed mono 44.1 kHz PCM16 without changing any samples.")
parser.add_argument("wav", type=Path)
args = parser.parse_args()
with wave.open(str(args.wav), "rb") as source:
    if (source.getnchannels(), source.getsampwidth(), source.getframerate(), source.getcomptype()) != (1, 2, 44100, "NONE"):
        parser.error("Expected 44.1 kHz mono PCM16 WAV")
    frames = source.getnframes()
    pcm = source.readframes(frames)
if not frames or len(pcm) != frames * 2:
    parser.error("Empty or incomplete WAV")
output = Path(__file__).resolve().parents[1] / "audio" / "clip.pcm"
output.write_bytes(pcm)
print(f"{frames} frames, {len(pcm)} bytes, SHA-256 {hashlib.sha256(pcm).hexdigest()}")
