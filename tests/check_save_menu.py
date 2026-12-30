"""Keep test saves, configuration and SDL devices isolated from the player."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as work:
    env = {k: v for k, v in os.environ.items() if not k.startswith(('DB4A_', 'SDL_'))}
    env.update(SDL_VIDEODRIVER='dummy', DB4A_SAVES='games', DB4A_STATE='quick.db4a')
    subprocess.run([Path(sys.argv[1]).resolve()], cwd=work, env=env, check=True, timeout=15)
