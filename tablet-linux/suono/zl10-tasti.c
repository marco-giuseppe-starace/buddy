// SPDX-License-Identifier: GPL-2.0
/* ZL10: tasto Volume + (matrice KP di MT6582, tasto 0 = 115 nella tabella del kernel Android).
 * Volume - e' HOMEKEY del PMIC (114 in Android): arriva da mt6323-pwrkey, che pero' lo chiama KEY_VOLUMEUP come sul
 * tablet gemello; lo raddrizza l'app (volKey in piattaforma.cpp), che legge anche questo come KEY_VOLUMEDOWN.
 * Il clock va acceso PRIMA di leggere i registri, altrimenti il bus si blocca. */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/clk-provider.h>
#include <linux/input.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/workqueue.h>

static void __iomem *kp, *gpio;
static struct clk *clk;
static struct input_dev *in;
static struct delayed_work work;
static u16 idle[5], last[5];
static bool giu;
static u16 din[11], noisy[11];
static u8 cnt[176];

static void scan(u16 *m) { int i; for (i = 0; i < 5; i++) m[i] = readl(kp + 4 + 4 * i) & (i == 4 ? 0xff : 0xffff); }

/* Registri GPIO: 16 piedini per blocco da 0x10; +4 = set, +8 = clear */
#define G_DIR	0x000
#define G_PULLEN 0x100
#define G_PULLSEL 0x200
#define G_DOUT	0x400
#define G_DIN	0x500
static u32 g_get(int reg, int p) { return (readl(gpio + reg + p / 16 * 0x10) >> (p % 16)) & 1; }
static void g_put(int reg, int p, bool v) { writel(BIT(p % 16), gpio + reg + p / 16 * 0x10 + (v ? 4 : 8)); }
static int g_mode(int p) { return (readl(gpio + 0x600 + p / 5 * 0x10) >> (p % 5 * 3)) & 7; }

/* Piedini liberi (ingressi tenuti a zero): un tasto verso massa non si vedrebbe. Si tirano su per pochi microsecondi,
 * si legge e si rimettono com'erano: 0 = qualcosa li tiene a massa, cioe' il tasto e' premuto. */
static u8 liberi[128], basso[128];
static int nliberi;

static bool libero_a_massa(int p)
{
	bool low;

	g_put(G_PULLSEL, p, 1);
	udelay(12);
	low = !g_get(G_DIN, p);
	g_put(G_PULLSEL, p, 0);
	return low;
}

static void cerca_liberi(void)
{
	int p, i;

	for (p = 0; p < 141; p++) {
		if (g_mode(p) || g_get(G_DIR, p) || !g_get(G_PULLEN, p) || g_get(G_PULLSEL, p) || g_get(G_DIN, p))
			continue;
		for (i = 0; i < 5 && !libero_a_massa(p); i++)
			udelay(50);
		if (i == 5 && nliberi < ARRAY_SIZE(liberi))
			liberi[nliberi++] = p;
	}
	pr_info("zl10-tasti: %d piedini liberi sorvegliati\n", nliberi);
}

static bool premuto_libero(void)
{
	bool d = false;
	int i;

	for (i = 0; i < nliberi; i++) {
		if (!libero_a_massa(liberi[i])) {
			basso[i] = 0;
			continue;
		}
		if (basso[i] < 200)
			basso[i]++;
		if (basso[i] == 2)
			pr_info("zl10-tasti: TASTO sul GPIO %d\n", liberi[i]);
		d |= basso[i] >= 2;
	}
	return d;
}

/* Tasto tra riga 0 (75) e colonna 0 (74): il 74 va a zero per un istante e il 75, tirato su, lo segue */
static bool premuto_riga(void)
{
	bool low;

	if (!g_get(G_DIN, 75))
		return true;
	g_put(G_DOUT, 74, 0);
	g_put(G_DIR, 74, 1);
	udelay(12);
	low = !g_get(G_DIN, 75);
	g_put(G_DIR, 74, 0);
	return low;
}

/* Diario dei piedini che cambiano (chi cambia di continuo viene ignorato): serve a trovare tasti collegati altrove */
static void diario(void)
{
	int i, b;

	for (i = 0; i < 11; i++) {
		u16 v = readl(gpio + 0x500 + 0x10 * i), c = (v ^ din[i]) & ~noisy[i];

		din[i] = v;
		for (b = 0; c && b < 16; b++) {
			if (!(c & BIT(b)))
				continue;
			if (++cnt[i * 16 + b] > 24)
				noisy[i] |= BIT(b);
			else
				pr_info("zl10-tasti: GPIO %d = %d\n", i * 16 + b, !!(v & BIT(b)));
		}
	}
}

static void poll(struct work_struct *w)
{
	u16 m[5];
	bool d = false;
	int i;

	scan(m);
	diario();
	for (i = 0; i < 5; i++)
		d |= !!(idle[i] & ~m[i]);	/* premuto = bit a 0 */

	d |= premuto_riga();
	d |= premuto_libero();
	if (memcmp(m, last, sizeof(m))) {
		pr_info("zl10-tasti: %04x %04x %04x %04x %02x\n", m[0], m[1], m[2], m[3], m[4]);
		memcpy(last, m, sizeof(m));
	}
	if (d != giu) {
		pr_info("zl10-tasti: volume piu' %s\n", d ? "premuto" : "lasciato");
		giu = d;
		input_report_key(in, KEY_VOLUMEDOWN, d);
		input_sync(in);
	}
	schedule_delayed_work(&work, msecs_to_jiffies(30));
}

static int __init tasti_init(void)
{
	struct of_phandle_args a = { .args_count = 1, .args = { 12 } };	/* CLK_INFRA_KP */
	int ret, p;

	a.np = of_find_compatible_node(NULL, NULL, "mediatek,mt6582-infracfg");
	clk = of_clk_get_from_provider(&a);
	of_node_put(a.np);
	if (IS_ERR(clk))
		return PTR_ERR(clk);
	ret = clk_prepare_enable(clk);
	if (ret)
		goto put;
	ret = -ENOMEM;
	kp = ioremap(0x10011000, 0x100);
	gpio = ioremap(0x10005000, 0x1000);
	in = input_allocate_device();
	if (!kp || !gpio || !in)
		goto fail;
	for (p = 72; p <= 79; p++) {		/* piedini della tastiera come in Android: tutti in modo 1 tranne il 74 */
		void __iomem *r = gpio + 0x600 + p / 5 * 0x10;
		int s = p % 5 * 3;

		pr_info("zl10-tasti: GPIO %d era in modo %u\n", p, (readl(r) >> s) & 7);
		writel((readl(r) & ~(7u << s)) | ((p == 74 ? 0u : 1u) << s), r);
	}
	pr_info("zl10-tasti: KP_EN era %x, attesa %x\n", readl(kp + 0x24), readl(kp + 0x18));
	writel(0x400, kp + 0x18);
	writel(1, kp + 0x24);		/* come fa Android */
	msleep(50);
	cerca_liberi();
	memset(idle, 0xff, sizeof(idle));
	idle[4] = 0xff;
	scan(last);
	pr_info("zl10-tasti: a riposo %04x %04x %04x %04x %02x\n", last[0], last[1], last[2], last[3], last[4]);
	memcpy(idle, last, sizeof(idle));
	for (p = 0; p < 11; p++)
		din[p] = readl(gpio + 0x500 + 0x10 * p);
	in->name = "zl10-volume";
	input_set_capability(in, EV_KEY, KEY_VOLUMEDOWN);
	ret = input_register_device(in);
	if (ret)
		goto fail;
	INIT_DELAYED_WORK(&work, poll);
	schedule_delayed_work(&work, 0);
	return 0;
fail:
	if (in)
		input_free_device(in);
	if (gpio)
		iounmap(gpio);
	if (kp)
		iounmap(kp);
	clk_disable_unprepare(clk);
put:
	clk_put(clk);
	return ret;
}

static void __exit tasti_exit(void)
{
	cancel_delayed_work_sync(&work);
	input_unregister_device(in);
	iounmap(gpio);
	iounmap(kp);
	clk_disable_unprepare(clk);
	clk_put(clk);
}
module_init(tasti_init);
module_exit(tasti_exit);
MODULE_DESCRIPTION("ZL10 tasto volume");
MODULE_LICENSE("GPL");
