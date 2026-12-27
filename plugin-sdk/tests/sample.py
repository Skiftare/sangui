"""Wire test for the repository's trusted bundled panel sample ONLY.
Not an alternative plugin launcher and not evidence of sandbox isolation.
"""
import json
from pathlib import Path
import sys
import host

installed = Path(sys.argv[1])
m = host.manifest(json.loads((Path(__file__).parents[1] / "examples/panel/manifest.json").read_text()))
for kind, expected in [("render", "Sample widget"), ("widget.click", "Clicked: Sample widget")]:
    event = {"api":1, "kind":kind, "settings":{"label":"Sample widget"}, "input":""}
    data = host.encode(host.event(event,m,{"panel.widget"}))
    result = host.decode(host._bounded([str(installed / "plugin")],data,()))
    assert host.response(result,m,{"panel.widget"},event)["text"] == expected
print("Trusted Blood sample: render and click settings round trip passed")
