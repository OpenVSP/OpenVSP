#!/bin/sh
# Let users read a 3Dconnexion SpaceMouse on Linux, by installing a udev rule.  It is needed
# once per computer, as root:
#
#   sudo sh install_spacemouse_rule.sh
#
# To take the rule out again:
#
#   sudo sh install_spacemouse_rule.sh --remove

RULE=70-openvsp-spacemouse.rules
SOURCE=$( dirname "$0" )/$RULE
DEST=/etc/udev/rules.d/$RULE

die()
{
  echo "$( basename "$0" ): $*" >&2
  exit 1
}

case "$1" in
''|--remove) ;;
*) die "unknown option '$1'" ;;
esac

[ "$( id -u )" = 0 ] || die "run this as root: sudo sh $0 $1"
command -v udevadm > /dev/null || die "udevadm not found; this needs a system with udev"

if [ "$1" = --remove ]
then
  rm -f "$DEST" || die "could not remove $DEST"
  echo "Removed $DEST"
else
  [ -f "$SOURCE" ] || die "$SOURCE not found"
  mkdir -p /etc/udev/rules.d || die "could not make /etc/udev/rules.d"
  cp "$SOURCE" "$DEST" || die "could not write $DEST"
  chmod 644 "$DEST"
  echo "Installed $DEST"
fi

# Take the rule up now, for devices already plugged in too.
udevadm control --reload-rules || die "could not reload the udev rules; restart the computer"
udevadm trigger --subsystem-match=hidraw --action=add ||
  die "could not apply the rule to devices already plugged in; unplug the device and plug it in again"

echo "Done.  If OpenVSP does not find the device, unplug it and plug it in again."
