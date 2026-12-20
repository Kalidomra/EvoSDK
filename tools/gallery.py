"""Render sample game frames from the host preview into the README gallery."""
from html import escape

from evo import ROOT
from tools.preview import Game


def render():
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 824 232" width="1236" height="348">',
           '<title>Frames from HelloEvo, Star Catch and Glow Grid</title>',
           '<rect width="824" height="232" rx="8" fill="#101526"/>']
    for i, name in enumerate(("HelloEvo", "StarCatch", "GlowGrid")):
        game = Game(name)
        game.step()
        if name == "HelloEvo":
            game.step(64)
        elif name == "StarCatch":
            game.step(64)
            for _ in range(85):
                game.step()
        svg.append(f'<g transform="translate({12 + i * 272},9)">')
        svg.append('<rect width="256" height="192" rx="5" fill="#1b253c"/>')
        for y in range(24):
            line = game.row(y)
            text = line.strip()
            if text:
                x = (line.index(text) + len(text) / 2) * 8
                svg.append(f'<text x="{x}" y="{8*y+7}" fill="#f0f4ff" text-anchor="middle" '
                           f'font-family="monospace" font-size="9" xml:space="preserve">{escape(text)}</text>')
        paths = {}
        for x, y, color in game.pixels():
            paths.setdefault(color, []).append(f"M{x} {y}h1v1h-1z")
        for color, commands in paths.items():
            svg.append(f'<path fill="{color}" shape-rendering="crispEdges" d="{"".join(commands)}"/>')
        svg.append(f'<text x="128" y="211" font-family="monospace" fill="#61e1e4" '
                   f'text-anchor="middle" font-size="11">{name}</text></g>')
    svg.append('</svg>')
    (ROOT / "docs/examples.svg").write_text("\n".join(svg), encoding="utf-8")


if __name__ == "__main__":
    render()
