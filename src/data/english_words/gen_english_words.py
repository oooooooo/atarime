"""A tool to generate english_words.tsv from SCOWL and tech_words.txt.

Usage:
gen_english_words.py --scowl_dir scowl-2020.12.07/final \
  --tech_words tech_words.txt --output english_words.tsv

Each line of the output is "<word>\t<SCOWL size>", sorted by the lowercase word.
Smaller sizes mean more common words.
"""

import argparse
import pathlib
import re

# Larger sizes have too many rare words, which look like mistyped Japanese.
_MAX_SIZE = 60
_MAX_NAME_SIZE = 50
_TECH_WORD_SIZE = 20

# If a word is in several files of the same size, the first one is used.
_FILES = [
    ('english-words', _MAX_SIZE),
    ('american-words', _MAX_SIZE),
    ('english-upper', _MAX_NAME_SIZE),
    ('english-proper-names', _MAX_NAME_SIZE),
    ('american-proper-names', _MAX_NAME_SIZE),
    ('english-abbreviations', _MAX_NAME_SIZE),
    ('special-hacker', _MAX_NAME_SIZE),
]


def ReadScowl(scowl_dir):
  """Yields (size, word) in the order of priority."""
  for size in range(1, _MAX_SIZE + 1):
    for name, max_size in _FILES:
      path = scowl_dir / f'{name}.{size}'
      if size <= max_size and path.exists():
        for word in path.read_text(encoding='latin-1').splitlines():
          # Two-letter words are too short to tell from mistyped Japanese.
          if re.fullmatch(r'[A-Za-z]{3,}', word):
            yield size, word


def main():
  parser = argparse.ArgumentParser()
  parser.add_argument('--scowl_dir', type=pathlib.Path, required=True)
  parser.add_argument('--tech_words', type=pathlib.Path, required=True)
  parser.add_argument('--output', type=pathlib.Path, required=True)
  args = parser.parse_args()

  words = {}
  for word in args.tech_words.read_text(encoding='utf-8').split():
    words[word.lower()] = (word, _TECH_WORD_SIZE)
  for size, word in ReadScowl(args.scowl_dir):
    words.setdefault(word.lower(), (word, size))

  with args.output.open('w', encoding='utf-8', newline='\n') as output:
    for _, (word, size) in sorted(words.items()):
      output.write(f'{word}\t{size}\n')


if __name__ == '__main__':
  main()
