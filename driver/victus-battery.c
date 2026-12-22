// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * victus-battery - pause and resume battery charging on the HP Victus 16-r0xxx.
 *
 * The firmware has no percentage limit. It only knows "charge" and "do not
 * charge", through BIOS WMI command type 0x2B. This module exposes those two
 * and nothing else: forced discharge and the ship modes of the same command
 * are deliberately left out. The limit itself is kept by victusd.
 *
 *   /sys/devices/platform/victus-battery/charge_mode   auto | inhibit
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/acpi.h>
#include <linux/dmi.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/wmi.h>

#define BIOS_GUID		"5FB7F034-2C63-45E9-BE91-3D44E2C707E4"
#define BIOS_SIGNATURE		0x55434553U /* "SECU" */
#define BIOS_READ		0x01
#define BIOS_WRITE		0x02
#define BIOS_CHARGE_MODE	0x2B

#define CHARGE_AUTO		0x0000U
#define CHARGE_INHIBIT		0x0500U

struct bios_args {
	__le32 signature;
	__le32 command;
	__le32 commandtype;
	__le32 datasize;
	u8 data[128];
};

struct bios_return {
	__le32 sigpass;
	__le32 return_code;
	u8 data[];
};

static DEFINE_MUTEX(victus_lock);
static struct platform_device *victus_pdev;
static bool victus_inhibited;

/* Method 1 returns no data, method 2 returns four bytes. */
static int victus_bios_call(u32 command, u32 value, u32 insize, u8 *reply)
{
	struct acpi_buffer output = { ACPI_ALLOCATE_BUFFER, NULL };
	struct acpi_buffer input;
	struct bios_args *args;
	struct bios_return *ret_buf;
	union acpi_object *obj;
	__le32 data = cpu_to_le32(value);
	acpi_status status;
	int ret = 0;

	args = kzalloc(sizeof(*args), GFP_KERNEL);
	if (!args)
		return -ENOMEM;
	args->signature = cpu_to_le32(BIOS_SIGNATURE);
	args->command = cpu_to_le32(command);
	args->commandtype = cpu_to_le32(BIOS_CHARGE_MODE);
	args->datasize = cpu_to_le32(insize);
	memcpy(args->data, &data, sizeof(data));
	input.length = sizeof(*args);
	input.pointer = args;

	status = wmi_evaluate_method(BIOS_GUID, 0, reply ? 2 : 1, &input, &output);
	kfree(args);
	if (ACPI_FAILURE(status))
		return -EIO;

	obj = output.pointer;
	if (!obj || obj->type != ACPI_TYPE_BUFFER ||
	    obj->buffer.length < sizeof(*ret_buf) + (reply ? 4 : 0)) {
		ret = -EPROTO;
		goto out;
	}
	ret_buf = (struct bios_return *)obj->buffer.pointer;
	switch (le32_to_cpu(ret_buf->return_code)) {
	case 0:
		if (reply)
			memcpy(reply, ret_buf->data, 4);
		break;
	case 3: /* unknown command */
	case 4: /* unknown command type */
		ret = -EOPNOTSUPP;
		break;
	case 5: /* invalid parameters */
		ret = -EINVAL;
		break;
	default:
		pr_debug("BIOS error 0x%x\n", le32_to_cpu(ret_buf->return_code));
		ret = -EIO;
	}
out:
	kfree(output.pointer);
	return ret;
}

static int victus_read_mode(u8 reply[4])
{
	int ret = victus_bios_call(BIOS_READ, 0, 4, reply);

	if (ret == -EINVAL)
		ret = victus_bios_call(BIOS_READ, 0, 0, reply);
	return ret;
}

static ssize_t charge_mode_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	u8 reply[4] = {};
	int ret;

	mutex_lock(&victus_lock);
	ret = victus_read_mode(reply);
	mutex_unlock(&victus_lock);
	if (ret)
		return ret;

	switch (reply[0]) {
	case 0: /* automatic */
	case 1: /* automatic, charging now */
		return sysfs_emit(buf, "auto\n");
	case 4:
	case 5:
		return sysfs_emit(buf, "inhibit\n");
	default:
		return sysfs_emit(buf, "other %u\n", reply[0]);
	}
}

static ssize_t charge_mode_store(struct device *dev, struct device_attribute *attr,
				 const char *buf, size_t count)
{
	bool inhibit;
	int ret;

	if (sysfs_streq(buf, "auto"))
		inhibit = false;
	else if (sysfs_streq(buf, "inhibit"))
		inhibit = true;
	else
		return -EINVAL;

	mutex_lock(&victus_lock);
	ret = victus_bios_call(BIOS_WRITE, inhibit ? CHARGE_INHIBIT : CHARGE_AUTO, 4, NULL);
	if (!ret)
		victus_inhibited = inhibit;
	mutex_unlock(&victus_lock);
	return ret ? ret : count;
}
static DEVICE_ATTR_RW(charge_mode);

static struct attribute *victus_attrs[] = {
	&dev_attr_charge_mode.attr,
	NULL,
};
ATTRIBUTE_GROUPS(victus);

static const struct dmi_system_id victus_boards[] = {
	{
		.matches = {
			DMI_MATCH(DMI_BOARD_VENDOR, "HP"),
			DMI_EXACT_MATCH(DMI_BOARD_NAME, "8BBE"),
		},
	},
	{}
};
MODULE_DEVICE_TABLE(dmi, victus_boards);

static int __init victus_battery_init(void)
{
	const struct platform_device_info info = {
		.name = "victus-battery",
		.id = PLATFORM_DEVID_NONE,
	};
	u8 reply[4] = {};
	int ret;

	if (!dmi_check_system(victus_boards) || !wmi_has_guid(BIOS_GUID))
		return -ENODEV;

	ret = victus_read_mode(reply);
	if (ret) {
		pr_info("firmware does not offer charge control: %d\n", ret);
		return -ENODEV;
	}
	pr_info("charge mode reply %4ph\n", reply);

	victus_pdev = platform_device_register_full(&info);
	if (IS_ERR(victus_pdev))
		return PTR_ERR(victus_pdev);
	ret = device_add_groups(&victus_pdev->dev, victus_groups);
	if (ret)
		platform_device_unregister(victus_pdev);
	return ret;
}

static void __exit victus_battery_exit(void)
{
	device_remove_groups(&victus_pdev->dev, victus_groups);
	platform_device_unregister(victus_pdev);
	/* Never leave a battery that refuses to charge behind. */
	if (victus_inhibited)
		victus_bios_call(BIOS_WRITE, CHARGE_AUTO, 4, NULL);
}

module_init(victus_battery_init);
module_exit(victus_battery_exit);

MODULE_DESCRIPTION("Pause battery charging on the HP Victus 16-r0xxx");
MODULE_LICENSE("GPL");
MODULE_SOFTDEP("pre: hp-wmi post: hp-omen-extra");
