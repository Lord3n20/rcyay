# usrside-udev: systemd-udevd als Gerätemanager statt mdev (nur ohne systemd als PID 1)
if [ ! -d /run/systemd/system ] && [ -x /usr/lib/systemd/systemd-udevd ]; then
	[ -w /proc/sys/kernel/hotplug ] && echo >/proc/sys/kernel/hotplug
	/usr/lib/systemd/systemd-udevd --daemon
	/usr/bin/udevadm trigger --type=subsystems --action=add
	/usr/bin/udevadm trigger --type=devices --action=add
	# nicht auf alle Geräte warten (WLAN-/BT-/eGPU-Firmware dauert, Dienste und niri kommen mit Hotplug klar),
	# nur auf die Grafik, damit niri beim Autologin eine Karte findet (max. 5 s; ohne Grafikkarte gar nicht)
	if grep -qs '^0x03' /sys/bus/pci/devices/*/class; then
		udev_i=0
		while [ $udev_i -lt 50 ] && ! ls /dev/dri/card* >/dev/null 2>&1; do sleep 0.1; udev_i=$((udev_i + 1)); done
		unset udev_i
	fi
fi
