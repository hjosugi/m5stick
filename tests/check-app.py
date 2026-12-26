"""Use the validator from the selected Muse Gadget SDK checkout."""
import runpy
import sys
from pathlib import Path

sdk = runpy.run_path(str(Path(sys.argv[1]) / "build.py"))
api = sdk["Api"]()
errors, warnings = sdk["check"](sys.argv[2], api)
if errors or warnings:
    raise SystemExit("\n".join(errors + warnings))
print(f"Muse API {api.version} OK")
