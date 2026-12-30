#include "common.h"
#include "vnstat_tests.h"
#include "ifinfo_tests.h"
#include "ifinfo.h"
#include "dbaccess.h"
#include "misc.h"
#include "cfg.h"
#include "ibw.h"

#if defined(BSD_VNSTAT) || defined(CHECK_VNSTAT)
#include <ifaddrs.h>

#define MOCK_IFADDRS_MAX 8

static struct ifaddrs mock_ifaddrs[MOCK_IFADDRS_MAX];
static struct sockaddr mock_ifaddrs_addrs[MOCK_IFADDRS_MAX];
static struct if_data mock_ifaddrs_data[MOCK_IFADDRS_MAX];
static char mock_ifaddrs_names[MOCK_IFADDRS_MAX][MAXIFLEN];
static int mock_ifaddrs_count;

static void mock_ifaddrs_reset(void)
{
	memset(mock_ifaddrs, 0, sizeof(mock_ifaddrs));
	memset(mock_ifaddrs_addrs, 0, sizeof(mock_ifaddrs_addrs));
	memset(mock_ifaddrs_data, 0, sizeof(mock_ifaddrs_data));
	memset(mock_ifaddrs_names, 0, sizeof(mock_ifaddrs_names));
	mock_ifaddrs_count = 0;
}

static void mock_ifaddrs_add(const char *name, const int has_addr, const int family, const int has_data, const uint64_t baudrate)
{
	int i;

	ck_assert_int_lt(mock_ifaddrs_count, MOCK_IFADDRS_MAX);
	i = mock_ifaddrs_count;
	strncpy_nt(mock_ifaddrs_names[i], name, MAXIFLEN);
	mock_ifaddrs[i].ifa_name = mock_ifaddrs_names[i];
	if (has_addr) {
		mock_ifaddrs_addrs[i].sa_family = (unsigned short)family;
		mock_ifaddrs[i].ifa_addr = &mock_ifaddrs_addrs[i];
	}
	if (has_data) {
		mock_ifaddrs_data[i].ifi_ibytes = 11;
		mock_ifaddrs_data[i].ifi_obytes = 22;
		mock_ifaddrs_data[i].ifi_ipackets = 3;
		mock_ifaddrs_data[i].ifi_opackets = 4;
		mock_ifaddrs_data[i].ifi_baudrate = baudrate;
		mock_ifaddrs[i].ifa_data = &mock_ifaddrs_data[i];
	}
	if (i > 0) {
		mock_ifaddrs[i - 1].ifa_next = &mock_ifaddrs[i];
	}
	mock_ifaddrs_count++;
}

int getifaddrs(struct ifaddrs **ifap)
{
	if (mock_ifaddrs_count == 0) {
		*ifap = NULL;
		return 0;
	}

	*ifap = &mock_ifaddrs[0];
	return 0;
}

void freeifaddrs(struct ifaddrs *ifa)
{
	(void)ifa;
}
#endif

START_TEST(getifliststring_no_source)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	ck_assert_int_eq(getifliststring(&ifacelist, 0), 0);
	ck_assert_str_eq(ifacelist, "");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_one_interface)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethunusual", 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 1), 1);
	ck_assert_str_eq(ifacelist, "ethunusual ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_one_interface_with_speed)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethunusual", 0, 0, 0, 0);
	fake_sys_class_net("ethunusual", 0, 0, 0, 0, 10);

	ck_assert_int_eq(getifliststring(&ifacelist, 1), 1);
	ck_assert_str_eq(ifacelist, "ethunusual (10 Mbit) ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_multiple_interfaces)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "random", 0, 0, 0, 0);
	fake_proc_net_dev("a", "interfaces", 0, 0, 0, 0);
	fake_proc_net_dev("a", "having", 0, 0, 0, 0);
	fake_proc_net_dev("a", "fun", 0, 0, 0, 0);
	fake_proc_net_dev("a", "i", 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_str_eq(ifacelist, "random interfaces having fun i ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_multiple_interfaces_validating)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "random", 0, 0, 0, 0);
	fake_proc_net_dev("a", "interfaces", 0, 0, 0, 0);
	fake_proc_net_dev("a", "having", 0, 0, 0, 0);
	fake_proc_net_dev("a", "sit0", 0, 0, 0, 0);
	fake_proc_net_dev("a", "fun", 0, 0, 0, 0);
	fake_proc_net_dev("a", "lo0", 0, 0, 0, 0);
	fake_proc_net_dev("a", "eth0:0", 0, 0, 0, 0);
	fake_proc_net_dev("a", "i", 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_str_eq(ifacelist, "random interfaces having fun i ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_long_interface_names)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "random", 0, 0, 0, 0);
	fake_proc_net_dev("a", "interfaces", 0, 0, 0, 0);
	fake_proc_net_dev("a", "having", 0, 0, 0, 0);
	fake_proc_net_dev("a", "toomuchfun", 0, 0, 0, 0);
	fake_proc_net_dev("a", "longinterfaceislong", 0, 0, 0, 0);
	fake_proc_net_dev("a", "longestinterfaceislongerthanshouldbeexpectedanywhereinanormallyfunctioningenvironment", 0, 0, 0, 0);
	fake_proc_net_dev("a", "a", 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_str_eq(ifacelist, "random interfaces having toomuchfun longinterfaceislong a ");

	free(ifacelist);
}
END_TEST

static void append_proc_net_dev_line(const char *line)
{
	FILE *fp;
	char filename[512];

	create_testdir();
	create_directory(TESTPROCDIR);

	snprintf(filename, 512, "%s/dev", TESTPROCDIR);
	fp = fopen(filename, "a");
	ck_assert_ptr_ne(fp, NULL);
	fprintf(fp, "%s\n", line);
	fclose(fp);
}

static void collect_iflist_names(iflist *ifl, char *buffer, size_t buflen)
{
	iflist *iterator = ifl;

	buffer[0] = '\0';
	while (iterator != NULL) {
		ck_assert_int_lt(strlen(buffer) + strlen(iterator->interface) + 2, buflen);
		strcat(buffer, iterator->interface);
		strcat(buffer, " ");
		iterator = iterator->next;
	}
}

START_TEST(getiflist_proc_keeps_colon_alias_when_not_validating)
{
	iflist *ifl = NULL;
	char names[128];

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "eth0", 1, 2, 3, 4);
	fake_proc_net_dev("a", "eth0:0", 5, 6, 7, 8);

	ck_assert_int_eq(getiflist(&ifl, 0, 0), 1);
	collect_iflist_names(ifl, names, sizeof(names));
	ck_assert_str_eq(names, "lo eth0 eth0:0 ");

	iflistfree(&ifl);
}
END_TEST

START_TEST(getifliststring_proc_skips_32_to_63_char_names)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "abcdefghijklmnopqrstuvwxyz01234", 0, 0, 0, 0);
	fake_proc_net_dev("a", "abcdefghijklmnopqrstuvwxyz012345", 0, 0, 0, 0);
	fake_proc_net_dev("a", "abcdefghijklmnopqrstuvwxyz0123456789abcd", 0, 0, 0, 0);
	fake_proc_net_dev("a", "eth0", 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_str_eq(ifacelist, "abcdefghijklmnopqrstuvwxyz01234 eth0 ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_proc_skips_blank_and_malformed_lines)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "eth0", 1, 2, 3, 4);
	append_proc_net_dev_line("");
	append_proc_net_dev_line(":");
	append_proc_net_dev_line("   ");
	fake_proc_net_dev("a", "eth1", 5, 6, 7, 8);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_str_eq(ifacelist, "eth0 eth1 ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_sysclassnet_one_interface)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("ethunusual", 0, 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 1), 1);
	ck_assert_str_eq(ifacelist, "ethunusual ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_sysclassnet_one_interface_with_speed)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("ethunusual", 0, 0, 0, 0, 10);

	ck_assert_int_eq(getifliststring(&ifacelist, 1), 1);
	ck_assert_str_eq(ifacelist, "ethunusual (10 Mbit) ");

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_sysclassnet_multiple_interfaces)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("random", 0, 0, 0, 0, 0);
	fake_sys_class_net("interfaces", 0, 0, 0, 0, 0);
	fake_sys_class_net("having", 0, 0, 0, 0, 0);
	fake_sys_class_net("fun", 0, 0, 0, 0, 0);
	fake_sys_class_net("i", 0, 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_int_eq(strlen(ifacelist), 31);

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_sysclassnet_multiple_interfaces_validating)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("lo", 0, 0, 0, 0, 0);
	fake_sys_class_net("random", 0, 0, 0, 0, 0);
	fake_sys_class_net("lo0", 0, 0, 0, 0, 0);
	fake_sys_class_net("interfaces", 0, 0, 0, 0, 0);
	fake_sys_class_net("having", 0, 0, 0, 0, 0);
	fake_sys_class_net("fun", 0, 0, 0, 0, 0);
	fake_sys_class_net("sit0", 0, 0, 0, 0, 0);
	fake_sys_class_net("eth0:0", 0, 0, 0, 0, 0);
	fake_sys_class_net("i", 0, 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_int_eq(strlen(ifacelist), 31);

	free(ifacelist);
}
END_TEST

START_TEST(getifliststring_sysclassnet_long_interface_names)
{
	char *ifacelist;

	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("random", 0, 0, 0, 0, 0);
	fake_sys_class_net("interfaces", 0, 0, 0, 0, 0);
	fake_sys_class_net("having", 0, 0, 0, 0, 0);
	fake_sys_class_net("toomuchfun", 0, 0, 0, 0, 0);
	fake_sys_class_net("longinterfaceislong", 0, 0, 0, 0, 0);
	fake_sys_class_net("longestinterfaceislongerthanshouldbeexpectedanywhereinanormallyfunctioningenvironment", 0, 0, 0, 0, 0);
	fake_sys_class_net("a", 0, 0, 0, 0, 0);

	ck_assert_int_eq(getifliststring(&ifacelist, 0), 1);
	ck_assert_int_eq(strlen(ifacelist), 58);

	free(ifacelist);
}
END_TEST

START_TEST(readproc_no_file)
{
	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	ck_assert_int_eq(readproc("ethunusual"), 0);
}
END_TEST

START_TEST(readproc_not_found)
{
	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);

	ck_assert_int_eq(readproc("ethunusual"), 0);
}
END_TEST

START_TEST(readproc_success)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);
	fake_proc_net_dev("a", "ethunusual", 1, 2, 3, 4);

	ck_assert_int_eq(readproc("ethunusual"), 1);
	ck_assert_str_eq(ifinfo.name, "ethunusual");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1);
	ck_assert_int_eq(ifinfo.tx, 2);
	ck_assert_int_eq(ifinfo.rxp, 3);
	ck_assert_int_eq(ifinfo.txp, 4);
}
END_TEST

START_TEST(readproc_does_not_match_colon_alias_prefix)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "eth0:0", 999, 888, 777, 666);
	fake_proc_net_dev("a", "eth0", 1, 2, 3, 4);

	ck_assert_int_eq(readproc("eth0"), 1);
	ck_assert_str_eq(ifinfo.name, "eth0");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1);
	ck_assert_int_eq(ifinfo.tx, 2);
	ck_assert_int_eq(ifinfo.rxp, 3);
	ck_assert_int_eq(ifinfo.txp, 4);
}
END_TEST

START_TEST(readproc_parses_counters_without_space_after_colon)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);
	append_proc_net_dev_line("  eth0:1234567     89    0    0    0     0          0         0  7654321     98    0    0    0     0       0          0");

	ck_assert_int_eq(readproc("eth0"), 1);
	ck_assert_str_eq(ifinfo.name, "eth0");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1234567);
	ck_assert_int_eq(ifinfo.tx, 7654321);
	ck_assert_int_eq(ifinfo.rxp, 89);
	ck_assert_int_eq(ifinfo.txp, 98);
}
END_TEST

START_TEST(readproc_skips_blank_and_truncated_lines)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);
	append_proc_net_dev_line("");
	append_proc_net_dev_line("  eth0: 1");
	fake_proc_net_dev("a", "eth0", 1, 2, 3, 4);

	ck_assert_int_eq(readproc("eth0"), 1);
	ck_assert_str_eq(ifinfo.name, "eth0");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1);
	ck_assert_int_eq(ifinfo.tx, 2);
	ck_assert_int_eq(ifinfo.rxp, 3);
	ck_assert_int_eq(ifinfo.txp, 4);
}
END_TEST

START_TEST(readsysclassnet_not_found)
{
	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("ethwrong", 10, 20, 30, 40, 50);

	ck_assert_int_eq(readsysclassnet("ethunusual"), 0);
}
END_TEST

START_TEST(readsysclassnet_success)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("ethwrong", 10, 20, 30, 40, 50);
	fake_sys_class_net("ethunusual", 1, 2, 3, 4, 5);

	ck_assert_int_eq(readsysclassnet("ethunusual"), 1);
	ck_assert_str_eq(ifinfo.name, "ethunusual");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1);
	ck_assert_int_eq(ifinfo.tx, 2);
	ck_assert_int_eq(ifinfo.rxp, 3);
	ck_assert_int_eq(ifinfo.txp, 4);
}
END_TEST

START_TEST(getifinfo_not_found)
{
	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);

	suppress_output();

	ck_assert_int_eq(getifinfo("ethunusual"), 0);
}
END_TEST

START_TEST(getifinfo_success)
{
	linuxonly;

	noexit = 0;
	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "ethwrong", 10, 20, 30, 40);
	fake_proc_net_dev("a", "ethunusual", 1, 2, 3, 4);

	suppress_output();

	ck_assert_int_eq(getifinfo("ethunusual"), 1);
	ck_assert_str_eq(ifinfo.name, "ethunusual");
	ck_assert_int_eq(ifinfo.filled, 1);
	ck_assert_int_eq(ifinfo.rx, 1);
	ck_assert_int_eq(ifinfo.tx, 2);
	ck_assert_int_eq(ifinfo.rxp, 3);
	ck_assert_int_eq(ifinfo.txp, 4);
}
END_TEST

START_TEST(isifavailable_knows_interface_availability)
{
	linuxonly;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_proc_net_dev("w", "eth0", 10, 20, 30, 40);
	fake_proc_net_dev("a", "eth1", 1, 2, 3, 4);

	suppress_output();

	ck_assert_int_eq(isifavailable("eth0"), 1);
	ck_assert_int_eq(isifavailable("eth1"), 1);
	ck_assert_int_eq(isifavailable("eth2"), 0);
}
END_TEST

START_TEST(istun_knows_what_a_tun_interface_looks_like)
{
	linuxonly;

	ck_assert_int_eq(istun("eth0"), 0);
	ck_assert_int_eq(istun("not_tun0"), 0);
	ck_assert_int_eq(istun("tun"), 0);
	ck_assert_int_eq(istun("tuna"), 0);
	ck_assert_int_eq(istun("tun0"), 1);
	ck_assert_int_eq(istun("tun1"), 1);
	ck_assert_int_eq(istun("tun12"), 1);
	ck_assert_int_eq(istun("tun123"), 1);
	ck_assert_int_eq(istun("tun1234"), 1);
}
END_TEST

#if defined(BSD_VNSTAT) || defined(CHECK_VNSTAT)
START_TEST(getiflist_bsd_skips_entries_with_null_ifa_addr)
{
	iflist *ifl = NULL;
	char names[128];

	mock_ifaddrs_reset();
	mock_ifaddrs_add("tun0", 0, 0, 0, 0);
	mock_ifaddrs_add("em0", 1, AF_LINK, 1, 100000000);

	ck_assert_int_eq(getiflist_bsd(&ifl, 0, 0), 1);
	collect_iflist_names(ifl, names, sizeof(names));
	ck_assert_str_eq(names, "em0 ");

	iflistfree(&ifl);
}
END_TEST

START_TEST(getifdata_skips_matching_entries_with_null_ifa_addr)
{
	struct if_data ifd;

	mock_ifaddrs_reset();
	mock_ifaddrs_add("em0", 0, 0, 0, 0);
	mock_ifaddrs_add("em0", 1, AF_LINK, 1, 100000000);

	memset(&ifd, 0, sizeof(ifd));
	ck_assert_int_eq(getifdata("em0", &ifd), 1);
	ck_assert_int_eq(ifd.ifi_ibytes, 11);
	ck_assert_int_eq(ifd.ifi_obytes, 22);
	ck_assert_int_eq(ifd.ifi_ipackets, 3);
	ck_assert_int_eq(ifd.ifi_opackets, 4);
}
END_TEST

START_TEST(getiflist_bsd_uses_maxbw_override_when_getting_speed)
{
	iflist *ifl = NULL;

	ck_assert_int_eq(remove_directory(TESTDIR), 1);
	fake_sys_class_net("em0", 0, 0, 0, 0, 100);

	mock_ifaddrs_reset();
	mock_ifaddrs_add("em0", 1, AF_LINK, 1, 100000000);

	ibwflush();
	ck_assert_int_eq(ibwadd("em0", 42), 1);

	ck_assert_int_eq(getiflist_bsd(&ifl, 1, 0), 1);
	ck_assert_ptr_ne(ifl, NULL);
	ck_assert_str_eq(ifl->interface, "em0");
	ck_assert_int_eq(ifl->bandwidth, 42);

	iflistfree(&ifl);
	ibwflush();
}
END_TEST
#endif

void add_ifinfo_tests(Suite *s)
{
	TCase *tc_ifinfo = tcase_create("Ifinfo");
	tcase_add_checked_fixture(tc_ifinfo, setup, teardown);
	tcase_add_unchecked_fixture(tc_ifinfo, setup, teardown);
	tcase_add_test(tc_ifinfo, getifliststring_no_source);
	tcase_add_test(tc_ifinfo, getifliststring_proc_one_interface);
	tcase_add_test(tc_ifinfo, getifliststring_proc_one_interface_with_speed);
	tcase_add_test(tc_ifinfo, getifliststring_proc_multiple_interfaces);
	tcase_add_test(tc_ifinfo, getifliststring_proc_multiple_interfaces_validating);
	tcase_add_test(tc_ifinfo, getifliststring_proc_long_interface_names);
	tcase_add_test(tc_ifinfo, getiflist_proc_keeps_colon_alias_when_not_validating);
	tcase_add_test(tc_ifinfo, getifliststring_proc_skips_32_to_63_char_names);
	tcase_add_test(tc_ifinfo, getifliststring_proc_skips_blank_and_malformed_lines);
	tcase_add_test(tc_ifinfo, getifliststring_sysclassnet_one_interface);
	tcase_add_test(tc_ifinfo, getifliststring_sysclassnet_one_interface_with_speed);
	tcase_add_test(tc_ifinfo, getifliststring_sysclassnet_multiple_interfaces);
	tcase_add_test(tc_ifinfo, getifliststring_sysclassnet_multiple_interfaces_validating);
	tcase_add_test(tc_ifinfo, getifliststring_sysclassnet_long_interface_names);
	tcase_add_test(tc_ifinfo, readproc_no_file);
	tcase_add_test(tc_ifinfo, readproc_not_found);
	tcase_add_test(tc_ifinfo, readproc_success);
	tcase_add_test(tc_ifinfo, readproc_does_not_match_colon_alias_prefix);
	tcase_add_test(tc_ifinfo, readproc_parses_counters_without_space_after_colon);
	tcase_add_test(tc_ifinfo, readproc_skips_blank_and_truncated_lines);
	tcase_add_test(tc_ifinfo, readsysclassnet_not_found);
	tcase_add_test(tc_ifinfo, readsysclassnet_success);
	tcase_add_test(tc_ifinfo, getifinfo_not_found);
	tcase_add_test(tc_ifinfo, getifinfo_success);
	tcase_add_test(tc_ifinfo, isifavailable_knows_interface_availability);
	tcase_add_test(tc_ifinfo, istun_knows_what_a_tun_interface_looks_like);
#if defined(BSD_VNSTAT) || defined(CHECK_VNSTAT)
	tcase_add_test(tc_ifinfo, getiflist_bsd_skips_entries_with_null_ifa_addr);
	tcase_add_test(tc_ifinfo, getifdata_skips_matching_entries_with_null_ifa_addr);
	tcase_add_test(tc_ifinfo, getiflist_bsd_uses_maxbw_override_when_getting_speed);
#endif
	suite_add_tcase(s, tc_ifinfo);
}
