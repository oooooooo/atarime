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

"""Tests for build_tools.build_label."""

import datetime
import os
import re
import subprocess
import sys

from absl.testing import absltest
from build_tools import build_label


class BuildLabelTest(absltest.TestCase):

  def testLabelIsTheTimeInJapan(self):
    utc = datetime.datetime(2026, 12, 31, 6, 24, tzinfo=datetime.timezone.utc)
    self.assertEqual(build_label.FormatLabel(utc), '2026.1231.1524')

  def testLabelKeepsLeadingZeros(self):
    utc = datetime.datetime(2027, 1, 4, 15, 7, tzinfo=datetime.timezone.utc)
    self.assertEqual(build_label.FormatLabel(utc), '2027.0105.0007')

  def testStatusBecomesHeader(self):
    status = subprocess.run(
        [sys.executable, build_label.__file__],
        check=True, capture_output=True, text=True).stdout
    label = re.fullmatch(
        r'STABLE_ATARIME_BUILD_LABEL (\d{4}\.\d{4}\.\d{4})\n', status).group(1)

    status_file = self.create_tempfile(
        content='BUILD_USER someone\n' + status).full_path
    header = os.path.join(self.create_tempdir().full_path, 'build_label.h')
    subprocess.run(
        [sys.executable, build_label.__file__,
         '--status_file', status_file, '--output', header],
        check=True)
    with open(header, encoding='utf-8') as f:
      self.assertIn('L"%s"' % label, f.read())


if __name__ == '__main__':
  absltest.main()
