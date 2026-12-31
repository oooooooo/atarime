# -*- coding: utf-8 -*-
# Copyright 2010-2021, Google Inc.
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are
# met:
#
#     * Redistributions of source code must retain the above copyright
# notice, this list of conditions and the following disclaimer.
#     * Redistributions in binary form must reproduce the above
# copyright notice, this list of conditions and the following disclaimer
# in the documentation and/or other materials provided with the
# distribution.
#     * Neither the name of Google Inc. nor the names of its
# contributors may be used to endorse or promote products derived from
# this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

"""Gives each build a label that tells when it was built.

Builds of this fork share the version of Mozc they are based on, so the version
cannot tell whether an update has reached an application.

  % python build_label.py
prints the label for the --workspace_status_command option of Bazel.

  % python build_label.py --status_file=stable-status.txt --output=build_label.h
writes the label in the status file of Bazel to a C++ header.
"""

import argparse
import datetime

_STATUS_KEY = 'STABLE_ATARIME_BUILD_LABEL'
_JST = datetime.timezone(datetime.timedelta(hours=9))


def FormatLabel(time):
  """Returns the label, e.g. "2026.1231.1524", for the time-zone aware time."""
  return time.astimezone(_JST).strftime('%Y.%m%d.%H%M')


def _ReadLabel(status_file):
  with open(status_file, encoding='utf-8') as f:
    for line in f:
      key, _, value = line.rstrip('\n').partition(' ')
      if key == _STATUS_KEY:
        return value
  raise ValueError('%s is not found in %s' % (_STATUS_KEY, status_file))


def main():
  parser = argparse.ArgumentParser()
  parser.add_argument('--status_file')
  parser.add_argument('--output')
  args = parser.parse_args()

  if not args.output:
    print(_STATUS_KEY, FormatLabel(datetime.datetime.now(datetime.timezone.utc)))
    return

  with open(args.output, 'w', encoding='utf-8') as f:
    f.write('inline constexpr wchar_t kBuildLabel[] = L"%s";\n'
            % _ReadLabel(args.status_file))


if __name__ == '__main__':
  main()
