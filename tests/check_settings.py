"""Run the SDL settings harness away from player config and desktop."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as work:
    env = {k: v for k, v in os.environ.items() if not k.startswith(('DB4A_', 'SDL_'))}
    env['SDL_VIDEODRIVER'] = 'dummy'
    subprocess.run([Path(sys.argv[1]).resolve()], check=True, cwd=work, env=env, timeout=15)

    # Start a fresh process so the in-memory config cache cannot mask
    # malformed values in the saved file.
    subprocess.run([Path(sys.argv[1]).resolve(), '--reload'], check=True,
                   cwd=work, env=env, timeout=15)
