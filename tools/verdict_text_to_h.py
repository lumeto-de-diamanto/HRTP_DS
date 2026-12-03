#!/usr/bin/env python3
"""Original TH01 verdict wording; native-size JIS strings from the selected font."""
import argparse
from pathlib import Path

LABELS = {
    'Game': '東方靈異伝', 'Rank': '難易度', 'Highest': '今回の最高得点',
    'Score': '最終得点', 'Continues': 'コンティニュー回数', 'Shrine': '神社',
    'Makai1': 'ゲート', 'Makai2': 'ヴィナの廃墟', 'Makai3': '堕ちたる神殿',
    'Jigoku1': '祠', 'Jigoku2': '炎の腐界', 'Jigoku3': '静かなる神殿',
    'MakaiTotal': '魔界ルート総合', 'JigokuTotal': '地獄ルート総合',
    'Title': '★★★あなたの称号★★★',
}
TITLES = (
    ('モンキー', '類人猿', 'ホモサピエンス', '超人', '靈神', '神を超越'),
    ('お子様ゲーマー', '似非スコアラー', 'ミドルスコアラー', 'ハイスコアラー', 'スーパーゲーマー', 'ゲーマーを超越'),
    ('腐ったみかん', 'ザックームの実', '禁断の林檎', '世界樹の葉', '黄帝九鼎神丹経', 'アムリタ'),
)


def main():
    from font16x16 import sjis_to_jis
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    lines = ['// Generated from original TH01 verdict text. No font pixels here.',
             '#pragma once', '#include <cstdint>', 'namespace verdict_text {',
             'struct Text {const uint16_t *jis;unsigned length;};']
    entries = list(LABELS.items()) + [(f'Title{g}_{t}', text) for g, family in enumerate(TITLES) for t, text in enumerate(family)]
    for name, text in entries:
        if len(text) > 16:
            raise ValueError(f'verdict text too wide: {text}')
        codes = ','.join(f'0x{sjis_to_jis(c.encode("cp932")):04x}' for c in text)
        lines += [f'inline constexpr uint16_t {name}_jis[]={{{codes}}}; // {text}',
                  f'inline constexpr Text {name}={{{name}_jis,{len(text)}}};']
    lines += ['inline constexpr Text titles[3][6]={']
    lines += ['    {'+','.join(f'Title{g}_{t}' for t in range(6))+'},' for g in range(3)]
    lines += ['};', '}']
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text('\n'.join(lines)+'\n', encoding='utf-8')


if __name__ == '__main__':
    main()
