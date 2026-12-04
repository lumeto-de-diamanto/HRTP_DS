#!/usr/bin/env python3
"""TH01 score text and approved Continue labels, using native-size JIS glyphs."""
import argparse
from pathlib import Path

TEXT = {
    'Heading': '強者の記録', 'Place': '位', 'Name': '名前', 'Score': '得点',
    'Register': '名前登録', 'Continue': 'Ｃｏｎｔｉｎｕｅ？', 'Yes': 'Ｙｅｓ', 'No': 'Ｎｏ',
    'GameOver': 'ＧＡＭＥ　ＯＶＥＲ',
    'None': '無', 'Shrine': '社', 'Makai': '魔', 'Hell': '地', 'Clear': '完',
    'ClearedMakai': '魔界', 'ClearedHell': '地獄',
}
RANKS = ('ＥＡＳＹ', 'ＮＯＲＭＡＬ', 'ＨＡＲＤ', 'ＬＵＮＡＴＩＣ')
PLACES = ('靈神', '太元帥明王', '天仙', '神仙', '地仙', '人仙', '仙女', '陰陽師', '靈媒師', '修業者')


def main():
    from font16x16 import sjis_to_jis
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    lines = ['// Generated from TH01 score/Continue text; pixels come from font.bmp.',
             '#pragma once', '#include <cstdint>', 'namespace score_text {',
             'struct Text {const uint16_t *jis;unsigned length;};']
    entries = list(TEXT.items()) + [(f'Rank{i}', text) for i, text in enumerate(RANKS)] + [(f'Place{i}', text) for i, text in enumerate(PLACES)]
    for name, text in entries:
        codes = ','.join(f'0x{sjis_to_jis(c.encode("cp932")):04x}' for c in text)
        lines += [f'inline constexpr uint16_t {name}_jis[]={{{codes}}}; // {text}',
                  f'inline constexpr Text {name}={{{name}_jis,{len(text)}}};']
    lines += ['inline constexpr Text ranks[]={'+','.join(f'Rank{i}' for i in range(4))+'};',
              'inline constexpr Text places[]={'+','.join(f'Place{i}' for i in range(10))+'};', '}']
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text('\n'.join(lines)+'\n', encoding='utf-8')


if __name__ == '__main__':
    main()
