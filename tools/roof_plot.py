#!/usr/bin/env python3
"""Plot the fitting selection directly from the bundled survey, without plotting packages."""
from argparse import ArgumentParser
from math import cos, sin
from pathlib import Path
from statistics import median

from check_assets import residual, returns


def plot():
    points = []
    for x, y, z, *_ in returns():
        dz = residual(x, y, z)
        if dz is not None:
            a = -0.42930233
            run = max(abs(cos(a)*x+sin(a)*y), abs(-sin(a)*x+cos(a)*y))
            points.append((x, y, z, run, dz))
    errors = [abs(p[-1]) for p in points]
    total = len(errors)
    close = sum(d < .1 for d in errors)
    typical = median(errors) * 100
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 438" role="img" aria-labelledby="title desc">',
             '<title id="title">Shinjuku Gyoen • Pavilion roof survey</title>',
             f'<desc id="desc">All {total} fitting samples in plan and profile. {close} are within 10 cm of the ideal hip roof. Median absolute vertical residual {typical:.2f} cm.</desc>',
             '<rect width="1120" height="438" rx="12" fill="#102628"/>',
             '<g font-family="system-ui,sans-serif" font-size="16" fill="#d7e7df">']
    grid, soft, green, amber = '#305054', '#acc6c0', '#72e4bb', '#ffab77'

    def text(x, y, label, size=16, color=soft, extra=''):
        lines.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" {extra}>{label}</text>')

    def line(x, y, u, v, color=grid, width=1):
        lines.append(f'<path d="M{x:g} {y:g}L{u:g} {v:g}" stroke="{color}" stroke-width="{width}"/>')

    def dot(x, y, color, r=2.55):
        lines.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r}" fill="{color}" fill-opacity=".84"/>')

    text(34, 37, '01    Plan   /   north up', 20, 'white')
    text(439, 37, '02    Height above pond   /   m', 20, 'white')
    text(1084, 37, f'{total} samples', 16, green, 'text-anchor="end"')
    for i in range(-3, 4):
        line(194+i*44, 67, 194+i*44, 347)
        line(50, 207+i*44, 338, 207+i*44)
    line(194, 65, 194, 347, '#668580')
    line(48, 207, 340, 207, '#668580')
    line(392, 22, 392, 379)
    line(56, 372, 100, 372, soft, 2)
    text(111, 378, '1 m')
    text(329, 378, 'E →', extra='text-anchor="end"')
    # Each point is projected onto the steepest descent of its roof face.
    def height(z):
        return 64 + (4.25-z)*168
    for i in range(6):
        y = height(4.25-i*.25)
        line(483, y, 1083, y)
        text(470, y+5, f'{4.25-i*.25:.2f}', 14, extra='text-anchor="end"')
    for i in range(6):
        x = 483+i*120
        line(x, 64, x, 342)
        text(x, 361, str(i), 14, extra='text-anchor="middle"')
    line(483, height(3.9148), 1083, height(3.9148-.229851*5), '#e9fff6', 1.75)
    text(783, 384, 'Horizontal run from apex along face   /   m', 15, extra='text-anchor="middle"')
    for x, y, z, run, dz in points:
        color = green if abs(dz) < .1 else amber
        dot(194+x*44, 207-y*44, color)
        dot(483+120*run, height(z), color)
    line(28, 395, 1092, 395)
    dot(45, 417, green, 5)
    text(60, 422, f'{close}  within 10 cm')
    dot(243, 417, amber, 5)
    text(258, 422, f'{total-close}  at least 10 cm')
    line(454, 417, 488, 417, '#e9fff6', 2)
    text(498, 422, 'Idealised hip roof')
    text(1083, 422, f'Median absolute vertical error    {typical:.2f} cm', 17, 'white', 'text-anchor="end"')
    return '\n'.join([*lines, '</g></svg>', ''])


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.suffix.lower() != '.svg':
        parser.error('Choose an SVG output path')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(plot(), encoding='utf-8')
