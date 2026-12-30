#!/usr/bin/env python3
# 说明：检查界面翻译覆盖、重复原文及占位符一致性。
"""Check marked UI strings, translation entries and placeholder preservation."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STRING = r'"(?:\\.|[^"\\])*"'


def decode(strings):
    return ''.join(json.loads(part) for part in re.findall(STRING, strings))


class TranslationCoverage(unittest.TestCase):
    def test_marked_strings_are_translated_and_placeholders_match(self):
        entries = {}
        for source, translated in re.findall(r'\{\s*(' + STRING + r')\s*,\s*(' + STRING + r')\s*\}',
                                               (ROOT / 'src/translations_en.inc').read_text()):
            key = json.loads(source)
            self.assertNotIn(key, entries, f'duplicate translation: {key}')
            entries[key] = json.loads(translated)
        for path in (ROOT / 'src').glob('*.cpp'):
            text = path.read_text()
            for match in re.finditer(r'Language::text\(\s*((?:' + STRING + r'\s*)+)\)', text):
                source = decode(match.group(1))
                self.assertIn(source, entries, f'{path.name}: {source}')
        for source, translated in entries.items():
            self.assertEqual(sorted(re.findall(r'%[1-9]', source)), sorted(re.findall(r'%[1-9]', translated)), source)

if __name__ == '__main__':
    unittest.main()
