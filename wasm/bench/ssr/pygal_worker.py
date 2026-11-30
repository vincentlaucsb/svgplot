import json
import platform
import struct
import sys
from importlib.metadata import version

from lxml import etree as lxml
from pygal.etree import etree

# region render-line
import pygal
from pygal.style import Style


class FixedRangeXY(pygal.XY):
    def _compute(self):
        super()._compute()
        # Keep the explicit ranges. Pygal skips the top tick if its y is exactly 0.
        self._box.margin = 1e-12


def render_line(points):
    chart = FixedRangeXY(
        width=720,
        height=400,
        explicit_size=True,
        xrange=(-2, 102),
        range=(-58, 58),
        x_labels=[-2, 24, 50, 76, 102],
        y_labels=[-58, -29, 0, 29, 58],
        show_x_guides=True,
        show_y_guides=True,
        show_legend=False,
        show_dots=True,
        dots_size=3.2,
        # Pygal reserves 31.6 px at left and 22 px at bottom for these labels.
        margin_left=40.4,
        margin_right=28,
        margin_top=54,
        margin_bottom=24,
        style=Style(colors=("#2563eb",), label_font_size=12),
        js=[],
    )
    chart.add("Series", points)
    return chart.render()
# endregion render-line


def main():
    if sys.argv[1:] == ["--versions"]:
        print(json.dumps({
            "python": platform.python_version(),
            "pygal": version("pygal"),
            "pygalXmlBackend": "lxml.etree" if etree.lxml else "xml.etree.ElementTree",
            "lxml": version("lxml"),
            "libxml2": ".".join(map(str, lxml.LIBXML_VERSION)),
        }))
        return

    for request in sys.stdin.buffer:
        svg = render_line(json.loads(request))
        sys.stdout.buffer.write(struct.pack("<I", len(svg)))
        sys.stdout.buffer.write(svg)
        sys.stdout.buffer.flush()


if __name__ == "__main__":
    main()
