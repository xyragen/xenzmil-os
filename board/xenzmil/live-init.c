/* Copyright (C) 2026 Xyragen */
/* Proprietary Software */
/* All Rights Reserved. */
/*
 * Use of this software is permitted only as authorized
 * under an applicable license agreement.
 *
 * Unauthorized copying, modification, or redistribution
 * of the source code is prohibited.
 */
/*
 * Minimal live-ISO initramfs init.
 *
 * It finds the XenzmilOS ISO on a CD-ROM device, mounts the squashfs root
 * filesystem read-only, layers a tmpfs overlay over it, moves the kernel
 * filesystems and starts /sbin/init in the new root.
 */

#define _GNU_SOURCE

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/loop.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static void msg(const char *fmt, ...)
{
	char buffer[512];
	va_list ap;
	int fd;

	va_start(ap, fmt);
	vsnprintf(buffer, sizeof(buffer), fmt, ap);
	va_end(ap);

	fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
	if (fd >= 0) {
		dprintf(fd, "xenz-live: %s\n", buffer);
		close(fd);
	}
	fd = open("/dev/console", O_WRONLY | O_CLOEXEC);
	if (fd >= 0) {
		dprintf(fd, "xenz-live: %s\n", buffer);
		close(fd);
	}
}

static int mount_one(const char *source, const char *target,
		     const char *fstype, unsigned long flags, const char *data)
{
	if (mount(source, target, fstype, flags, data) != 0) {
		msg("mount %s on %s failed: %s",
		    source ? source : fstype, target, strerror(errno));
		return -1;
	}
	return 0;
}

static int setup_loop(const char *image, char *device, size_t device_size)
{
	struct loop_info64 info;
	int control;
	int loop_fd;
	int image_fd;
	int number;

	control = open("/dev/loop-control", O_RDWR | O_CLOEXEC);
	if (control < 0) {
		msg("open /dev/loop-control failed: %s", strerror(errno));
		return -1;
	}
	number = ioctl(control, LOOP_CTL_GET_FREE);
	close(control);
	if (number < 0) {
		msg("LOOP_CTL_GET_FREE failed: %s", strerror(errno));
		return -1;
	}
	snprintf(device, device_size, "/dev/loop%d", number);

	loop_fd = open(device, O_RDWR | O_CLOEXEC);
	if (loop_fd < 0) {
		msg("open %s failed: %s", device, strerror(errno));
		return -1;
	}
	image_fd = open(image, O_RDONLY | O_CLOEXEC);
	if (image_fd < 0) {
		msg("open %s failed: %s", image, strerror(errno));
		close(loop_fd);
		return -1;
	}
	if (ioctl(loop_fd, LOOP_SET_FD, image_fd) < 0) {
		msg("LOOP_SET_FD failed: %s", strerror(errno));
		close(image_fd);
		close(loop_fd);
		return -1;
	}
	memset(&info, 0, sizeof(info));
	info.lo_flags = LO_FLAGS_READ_ONLY;
	snprintf((char *)info.lo_file_name, LO_NAME_SIZE, "%s", image);
	if (ioctl(loop_fd, LOOP_SET_STATUS64, &info) < 0) {
		msg("LOOP_SET_STATUS64 failed: %s", strerror(errno));
		ioctl(loop_fd, LOOP_CLR_FD, 0);
		close(image_fd);
		close(loop_fd);
		return -1;
	}
	close(image_fd);
	close(loop_fd);
	return 0;
}

static int media_has_image(const char *device)
{
	struct stat status;

	if (mount(device, "/cdrom", "iso9660", MS_RDONLY, "") != 0)
		return -1;
	if (stat("/cdrom/x86_64/airootfs.sfs", &status) != 0 ||
	    !S_ISREG(status.st_mode)) {
		umount("/cdrom");
		return -1;
	}
	return 0;
}

static int find_media(void)
{
	static const char *const candidates[] = {
		"/dev/sr0", "/dev/sr1", "/dev/sr2", "/dev/sr3", NULL
	};
	int index;

	for (index = 0; candidates[index] != NULL; index++) {
		if (media_has_image(candidates[index]) == 0) {
			msg("using live media %s", candidates[index]);
			return 0;
		}
	}
	return -1;
}

static int ext4_label(const char *device, char *label, size_t label_size)
{
	unsigned char superblock[1024];
	int fd;
	size_t index;

	fd = open(device, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	if (pread(fd, superblock, sizeof(superblock), 1024) !=
	    (ssize_t)sizeof(superblock)) {
		close(fd);
		return -1;
	}
	close(fd);
	if (superblock[56] != 0x53 || superblock[57] != 0xef)
		return -1;
	for (index = 0; index < 16 && index + 1 < label_size; index++) {
		if (superblock[120 + index] == '\0')
			break;
		label[index] = (char)superblock[120 + index];
	}
	label[index] = '\0';
	return 0;
}

static int find_persist_device(char *device, size_t device_size)
{
	DIR *directory;
	struct dirent *entry;

	directory = opendir("/dev");
	if (directory == NULL)
		return -1;
	while ((entry = readdir(directory)) != NULL) {
		char path[256];
		char label[64];
		struct stat status;

		if (strncmp(entry->d_name, "loop", 4) == 0 ||
		    strncmp(entry->d_name, "ram", 3) == 0 ||
		    strncmp(entry->d_name, "sr", 2) == 0 ||
		    strncmp(entry->d_name, "nbd", 3) == 0)
			continue;
		snprintf(path, sizeof(path), "/dev/%s", entry->d_name);
		if (stat(path, &status) != 0 || !S_ISBLK(status.st_mode))
			continue;
		label[0] = '\0';
		if (ext4_label(path, label, sizeof(label)) != 0 ||
		    strcmp(label, "xenzmil-persist") != 0)
			continue;
		snprintf(device, device_size, "%s", path);
		closedir(directory);
		return 0;
	}
	closedir(directory);
	return -1;
}

static void enter_root(const char *new_root)
{
	static const char *const directories[] = { "/dev", "/proc", "/sys", NULL };
	char target[256];
	int index;

	for (index = 0; directories[index] != NULL; index++) {
		snprintf(target, sizeof(target), "%s%s", new_root,
			 directories[index]);
		mkdir(target, 0755);
		if (mount(directories[index], target, NULL, MS_MOVE, NULL) != 0)
			msg("move %s failed: %s", directories[index],
			    strerror(errno));
	}
	if (chdir(new_root) != 0)
		msg("chdir %s failed: %s", new_root, strerror(errno));
	else if (chroot(".") != 0)
		msg("chroot failed: %s", strerror(errno));
	else {
		char *const argv[] = { "/sbin/init", NULL };
		char *const envp[] = {
			"HOME=/",
			"TERM=linux",
			"PATH=/usr/sbin:/usr/bin:/sbin:/bin",
			NULL
		};

		if (chdir("/") != 0)
			msg("chdir / failed: %s", strerror(errno));
		execve(argv[0], argv, envp);
		msg("exec /sbin/init failed: %s", strerror(errno));
	}
}

int main(void)
{
	char loop_device[64];
	const char *overlay_options =
		"lowerdir=/lower,upperdir=/overlay/upper,workdir=/overlay/work";

	mkdir("/dev", 0755);
	mkdir("/proc", 0755);
	mkdir("/sys", 0755);
	mount_one("devtmpfs", "/dev", "devtmpfs", 0, "");
	{
		int console = open("/dev/console", O_RDWR);

		if (console >= 0) {
			dup2(console, 0);
			dup2(console, 1);
			dup2(console, 2);
			if (console > 2)
				close(console);
		}
	}
	mount_one("proc", "/proc", "proc", 0, "");
	mount_one("sysfs", "/sys", "sysfs", 0, "");

	mkdir("/cdrom", 0755);
	mkdir("/lower", 0755);
	mkdir("/overlay", 0755);
	mkdir("/newroot", 0755);

	if (find_media() != 0) {
		msg("no XenzmilOS live media found");
		goto failed;
	}
	if (setup_loop("/cdrom/x86_64/airootfs.sfs", loop_device,
		       sizeof(loop_device)) != 0)
		goto failed;
	if (mount_one(loop_device, "/lower", "squashfs", MS_RDONLY, "") != 0)
		goto failed;
	{
		char persist_device[64];
		int persisted = 0;

		if (find_persist_device(persist_device,
					sizeof(persist_device)) == 0) {
			if (mount_one(persist_device, "/overlay", "ext4", 0,
				      "") == 0) {
				msg("using persistent overlay on %s",
				    persist_device);
				persisted = 1;
			} else {
				msg("persistent overlay mount failed; using tmpfs");
			}
		}
		if (!persisted &&
		    mount_one("tmpfs", "/overlay", "tmpfs", 0,
			      "mode=0755") != 0)
			goto failed;
	}
	if (mkdir("/overlay/upper", 0755) != 0 && errno != EEXIST)
		goto failed;
	if (mkdir("/overlay/work", 0755) != 0 && errno != EEXIST)
		goto failed;
	if (mount_one("overlay", "/newroot", "overlay", 0,
		      overlay_options) != 0)
		goto failed;

	msg("switching to live root");
	enter_root("/newroot");

failed:
	msg("live boot failed");
	for (;;)
		pause();
	return 1;
}
