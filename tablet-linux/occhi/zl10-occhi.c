// SPDX-License-Identifier: GPL-2.0
/* ZL10: alimentazioni delle fotocamere (MT6323), come kdCISModulePowerOn di Android.
 * echo 1 > /sys/module/zl10_occhi/parameters/acceso : VCAMIO 1,8 V, VCAMD 1,8 V (3), VCAMA 2,8 V, VCAMAF 2,8 V */
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/delay.h>
#include <linux/mfd/mt6323/registers.h>
static struct regmap *m;
static int acceso, vcamd = 3;
module_param(vcamd, int, 0600);	/* 0=1,2 1=1,3 2=1,5 3=1,8 V */
static void en(int reg, int bit, int on) { regmap_update_bits(m, reg, BIT(bit), on ? BIT(bit) : 0); }
static int alim(int on)
{
	if (on) {
		regmap_update_bits(m, MT6323_DIGLDO_CON52, 0x60, (vcamd & 3) << 5);
		regmap_update_bits(m, MT6323_ANALDO_CON10, 0x60, 0x60);
		regmap_update_bits(m, MT6323_DIGLDO_CON32, 0xE0, 5 << 5);
		en(MT6323_DIGLDO_CON53, 14, 1); msleep(2);
		en(MT6323_ANALDO_CON4, 15, 1); msleep(2);
		en(MT6323_DIGLDO_CON51, 14, 1); msleep(2);
		en(MT6323_DIGLDO_CON31, 15, 1); msleep(2);
	} else {
		en(MT6323_DIGLDO_CON31, 15, 0); en(MT6323_DIGLDO_CON51, 14, 0); en(MT6323_ANALDO_CON4, 15, 0); en(MT6323_DIGLDO_CON53, 14, 0);
	}
	{ static const u16 r[] = { 0x408, 0x412, 0x536, 0x538, 0x55a, 0x55c, 0x55e }; unsigned int i, v;
	  for (i = 0; i < ARRAY_SIZE(r); i++) { regmap_read(m, r[i], &v); pr_debug("zl10-occhi: %03x=%04x\n", r[i], v); } }
	return 0;
}
static int set(const char *v, const struct kernel_param *k)
{
	int r = param_set_int(v, k);
	return r ? r : m ? alim(acceso) : 0;
}
static const struct kernel_param_ops ops = { .set = set, .get = param_get_int };
module_param_cb(acceso, &ops, &acceso, 0600);
static int __init su(void)
{
	struct device *d = bus_find_device_by_name(&platform_bus_type, NULL, "1000d000.pwrap");
	m = d ? dev_get_regmap(d, NULL) : NULL; put_device(d);
	return m ? alim(acceso) : -ENODEV;
}
static void __exit giu(void) { alim(0); }
module_init(su); module_exit(giu);
MODULE_LICENSE("GPL"); MODULE_DESCRIPTION("ZL10 camera power");
