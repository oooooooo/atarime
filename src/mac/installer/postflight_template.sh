#!/bin/sh
CONSOLE_USER=`/usr/bin/stat -f%Su /dev/console`
/usr/bin/sudo -u $CONSOLE_USER /usr/bin/killall AtarimeConverter > /dev/null

if [ -n "$CONSOLE_USER" ] && [ "$CONSOLE_USER" != "root" ] && [ "$COMMAND_LINE_INSTALL" != "1" ]; then
  /usr/bin/sudo -u "$CONSOLE_USER" "/Library/Input Methods/Atarime.app/Contents/MacOS/Atarime" --register_input_source > /dev/null 2>&1 || true
fi

/usr/bin/true
