"""Encode the bank robbery between START and the starting grid of the full INP."""
import sys
from pathlib import Path
from extraer_final import convert

if __name__ == "__main__":
    # Samples 232 and 233 are black. Sample 234 already contains a strip of
    # the starting grid. Keep the audio duration and blank the whole tail.
    convert(Path(sys.argv[1]), Path(sys.argv[2]), frames=235, cuts=(), blank_tail=3)
