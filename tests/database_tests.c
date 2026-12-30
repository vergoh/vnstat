#include "common.h"
#include "vnstat_tests.h"
#include "database_tests.h"
#include "dbaccess.h"
#include "ifinfo.h"
#include "percentile.h"
#include "dbsql.h"
#include "dbshow.h"
#include "dbxml.h"
#include "dbjson.h"
#include "cfg.h"
#include "ibw.h"
#include "fs.h"

int writedb(DATA *data, const char *iface, const char *dirname, int newdb);
int backupdb(const char *current, const char *backup);
static int write_legacy_dbfile(DATA *data, const char *filename, int version);

START_TEST(initdb_activates_database)
{
	DATA data;
	initdb(&data);
	ck_assert_int_eq(data.active, 1);
}
END_TEST

START_TEST(readdb_with_empty_file)
{
	DATA data;
	disable_logprints();
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(create_zerosize_dbfile("existingdb"), 1);
	ck_assert_int_eq(readdb(&data, "existingdb", TESTDBDIR, 0), -1);
}
END_TEST

START_TEST(readdb_with_empty_file_and_backup)
{
	DATA data;
	disable_logprints();
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(create_zerosize_dbfile("existingdb"), 1);
	ck_assert_int_eq(create_zerosize_dbfile(".existingdb"), 1);
	ck_assert_int_eq(readdb(&data, "existingdb", TESTDBDIR, 0), -1);
}
END_TEST

START_TEST(readdb_with_nonexisting_file)
{
	DATA data;
	disable_logprints();
	strcpy(data.interface, "none");
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(readdb(&data, "existingdb", TESTDBDIR, 0), 1);
	ck_assert_str_eq(data.interface, "existingdb");
	ck_assert_str_eq(data.nick, "existingdb");
}
END_TEST

START_TEST(readdb_with_existing_dbfile)
{
	DATA data;
	initdb(&data);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(writedb(&data, "ethtest", TESTDBDIR, 1), 1);
	ck_assert_int_eq(check_dbfile_exists("ethtest", sizeof(DATA)), 1);

	strcpy(data.interface, "none");
	ck_assert_int_eq(readdb(&data, "ethtest", TESTDBDIR, 0), 0);
	ck_assert_str_eq(data.interface, "ethtest");
}
END_TEST

START_TEST(readdb_with_existing_dbfile_and_max_name_length)
{
	DATA data;
	initdb(&data);
	disable_logprints();
	strcpy(data.interface, "1234567890123456789012345678901");
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(writedb(&data, "1234567890123456789012345678901", TESTDBDIR, 1), 1);
	ck_assert_int_eq(check_dbfile_exists("1234567890123456789012345678901", sizeof(DATA)), 1);

	strcpy(data.interface, "none");
	ck_assert_int_eq(readdb(&data, "1234567890123456789012345678901", TESTDBDIR, 0), 0);
	ck_assert_str_eq(data.interface, "1234567890123456789012345678901");
}
END_TEST

START_TEST(readdb_with_existing_dbfile_with_rename)
{
	DATA data;
	initdb(&data);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(writedb(&data, "ethtest2", TESTDBDIR, 1), 1);
	ck_assert_int_eq(check_dbfile_exists("ethtest2", sizeof(DATA)), 1);

	strcpy(data.interface, "none");
	strcpy(data.nick, "none");
	ck_assert_int_eq(readdb(&data, "ethtest2", TESTDBDIR, 0), 0);
	ck_assert_str_eq(data.interface, "ethtest2");
	ck_assert_str_eq(data.nick, "ethtest2");
}
END_TEST

START_TEST(readdb_with_existing_dbfile_and_over_max_name_length)
{
	DATA data;
	initdb(&data);
	disable_logprints();
	strcpy(data.interface, "dummy");
	strcpy(data.nick, "dummy");
	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(writedb(&data, "1234567890123456789012345678901XX", TESTDBDIR, 1), 1);
	ck_assert_int_eq(check_dbfile_exists("1234567890123456789012345678901XX", sizeof(DATA)), 1);

	strcpy(data.interface, "none");
	strcpy(data.nick, "none");
	ck_assert_int_eq(readdb(&data, "1234567890123456789012345678901XX", TESTDBDIR, 0), 0);
	ck_assert_str_eq(data.interface, "1234567890123456789012345678901");
	ck_assert_str_eq(data.nick, "1234567890123456789012345678901");
}
END_TEST

START_TEST(validatedb_with_initdb)
{
	DATA data;
	initdb(&data);
	strcpy(data.interface, "ethtest");
	ck_assert_int_eq(validatedb(&data), 1);
}
END_TEST

START_TEST(validatedb_with_invalid_totals)
{
	DATA data;
	initdb(&data);
	suppress_output();
	strcpy(data.interface, "ethtest");
	data.day[0].rx++;
	ck_assert_int_eq(validatedb(&data), 0);
}
END_TEST

START_TEST(validatedb_with_top10_use)
{
	DATA data;
	initdb(&data);
	suppress_output();
	strcpy(data.interface, "ethtest");
	data.top10[0].used = 1;
	data.top10[1].used = 1;
	data.top10[2].used = 1;
	data.top10[5].used = 1;
	ck_assert_int_eq(validatedb(&data), 0);
}
END_TEST

START_TEST(validatedb_rejects_unsupported_legacy_version)
{
	DATA data;
	initdb(&data);
	suppress_output();
	strcpy(data.interface, "ethtest");
	data.version = 2;
	ck_assert_int_eq(validatedb(&data), 0);
	data.version = 0;
	ck_assert_int_eq(validatedb(&data), 0);
	data.version = -2;
	ck_assert_int_eq(validatedb(&data), 0);
}
END_TEST

START_TEST(validatedb_rejects_invalid_hour_and_timestamps)
{
	DATA data;
	initdb(&data);
	suppress_output();
	strcpy(data.interface, "ethtest");
	ck_assert_int_eq(validatedb(&data), 1);

	data.hour[0].date = -1;
	ck_assert_int_eq(validatedb(&data), 0);

	initdb(&data);
	strcpy(data.interface, "ethtest");
	data.created = -1;
	ck_assert_int_eq(validatedb(&data), 0);

	initdb(&data);
	strcpy(data.interface, "ethtest");
	data.day[0].date = -1;
	ck_assert_int_eq(validatedb(&data), 0);
}
END_TEST

START_TEST(validatedb_rejects_kib_remainder_and_mib_overflow)
{
	DATA data;
	initdb(&data);
	suppress_output();
	strcpy(data.interface, "ethtest");

	data.day[0].rxk = 1024;
	ck_assert_int_eq(validatedb(&data), 0);

	initdb(&data);
	strcpy(data.interface, "ethtest");
	data.totalrxk = 1024;
	ck_assert_int_eq(validatedb(&data), 0);

	initdb(&data);
	strcpy(data.interface, "ethtest");
	data.day[0].rx = (UINT64_MAX / 1024 / 1024) + 1;
	data.totalrx = data.day[0].rx;
	ck_assert_int_eq(validatedb(&data), 0);
}
END_TEST

START_TEST(readdb_rejects_unsupported_legacy_version)
{
	DATA data;
	int versions[] = {0, 1, 2, -2};
	int i;

	initdb(&data);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");

	for (i = 0; i < 4; i++) {
		ck_assert_int_eq(clean_testdbdir(), 1);
		ck_assert_int_eq(write_legacy_dbfile(&data, TESTDBDIR"/ethtest", versions[i]), 1);
		ck_assert_int_eq(readdb(&data, "ethtest", TESTDBDIR, 0), -1);
	}
}
END_TEST

START_TEST(readdb_uses_backup_when_primary_has_unsupported_version)
{
	DATA data, backup;

	initdb(&data);
	initdb(&backup);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");
	data.totalrx = 1;
	strcpy(backup.interface, "ethtest");
	strcpy(backup.nick, "ethtest");
	backup.totalrx = 999;

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(write_legacy_dbfile(&data, TESTDBDIR"/ethtest", 2), 1);
	ck_assert_int_eq(write_legacy_dbfile(&backup, TESTDBDIR"/.ethtest", LEGACYDBVERSION), 1);
	ck_assert_int_eq(readdb(&data, "ethtest", TESTDBDIR, 0), 0);
	ck_assert_int_eq(data.version, LEGACYDBVERSION);
	ck_assert_int_eq(data.totalrx, 999);
}
END_TEST

START_TEST(readdb_rejects_backup_with_unsupported_legacy_version)
{
	DATA data, backup;

	initdb(&data);
	initdb(&backup);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");
	strcpy(backup.interface, "ethtest");
	strcpy(backup.nick, "ethtest");
	backup.totalrx = 999;

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(create_zerosize_dbfile("ethtest"), 1);
	ck_assert_int_eq(write_legacy_dbfile(&backup, TESTDBDIR"/.ethtest", 2), 1);
	ck_assert_int_eq(readdb(&data, "ethtest", TESTDBDIR, 0), -1);
}
END_TEST

START_TEST(readdb_rejects_backup_with_newer_legacy_version)
{
	DATA data, backup;

	initdb(&data);
	initdb(&backup);
	disable_logprints();
	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");
	strcpy(backup.interface, "ethtest");
	strcpy(backup.nick, "ethtest");

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(create_zerosize_dbfile("ethtest"), 1);
	ck_assert_int_eq(write_legacy_dbfile(&backup, TESTDBDIR"/.ethtest", LEGACYDBVERSION + 1), 1);
	ck_assert_int_eq(readdb(&data, "ethtest", TESTDBDIR, 0), -1);
}
END_TEST

START_TEST(database_outputs_do_not_crash)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i < 100; i++) {
		ret = db_addtraffic_dated("something", (uint64_t)i * 1234, (uint64_t)i * 2345, (uint64_t)i * 85000);
		ck_assert_int_eq(ret, 1);
	}

	ret = db_setupdated("something", (time_t)i * 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	for (i = 0; i <= 4; i++) {
		cfg.ostyle = i;
		showdb("something", 0, "", "");
		showdb("something", 1, "", "");
		showdb("something", 2, "", "");
		showdb("something", 3, "", "");
		showdb("something", 4, "", "");
		showdb("something", 5, "", "");
		showdb("something", 6, "", "");
		showdb("something", 7, "", "");
		showdb("something", 9, "", "");
		showdb("something", 11, "", "");
		showdb("something", 12, "", "");
		showdb("something", 13, "", "");
	}

	xmlheader();
	showxml("something", 'd', "", "");
	showxml("something", 'm', "", "");
	showxml("something", 't', "", "");
	showxml("something", 'h', "", "");
	showxml("something", 'y', "", "");
	showxml("something", 'f', "", "");
	showxml("something", 'a', "", "");
	showxml("something", 's', "", "");
	showxml("something", 'p', "", "");
	xmlfooter();

	jsonheader(JSONVERSION);
	showjson("something", 0, 'd', "", "");
	showjson("something", 0, 'm', "", "");
	showjson("something", 0, 't', "", "");
	showjson("something", 0, 'h', "", "");
	showjson("something", 0, 'y', "", "");
	showjson("something", 0, 'f', "", "");
	showjson("something", 0, 'a', "", "");
	showjson("something", 1, 'a', "", "");
	showjson("something", 0, 's', "", "");
	showjson("something", 0, 'p', "", "");
	jsonfooter();

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

static void alias_test_setup(const char *alias)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth0", alias);
	ck_assert_int_eq(ret, 1);
}

START_TEST(jsondate_uses_utc_when_configured)
{
	char buffer[256], expected[128];
	time_t stamp;
	int pipe, len;

	memset(&buffer, '\0', sizeof(buffer));

	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	cfg.useutc = 1;
	validatecfg(CT_CLI);

	stamp = (time_t)get_timestamp(2024, 6, 15, 1, 30);
	snprintf(expected, sizeof(expected), "\"date\":{\"year\":2024,\"month\":6,\"day\":15},\"time\":{\"hour\":1,\"minute\":30},\"timestamp\":%" PRId64, (int64_t)stamp);

	pipe = pipe_output();
	jsondate(&stamp, 2);
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
}
END_TEST

START_TEST(xmldate_uses_utc_when_configured)
{
	char buffer[256], expected[160];
	time_t stamp;
	int pipe, len;

	memset(&buffer, '\0', sizeof(buffer));

	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	cfg.useutc = 1;
	validatecfg(CT_CLI);

	stamp = (time_t)get_timestamp(2024, 6, 15, 1, 30);
	snprintf(expected, sizeof(expected), "<date><year>2024</year><month>06</month><day>15</day></date><time><hour>01</hour><minute>30</minute></time><timestamp>%" PRId64 "</timestamp>", (int64_t)stamp);

	pipe = pipe_output();
	xmldate(&stamp, 2);
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
}
END_TEST

START_TEST(showjson_uses_utc_timestamps_when_configured)
{
	char buffer[2048], expected[64];
	uint64_t stamp, hourstamp;
	int ret, pipe, len;

	memset(&buffer, '\0', sizeof(buffer));

	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	cfg.useutc = 1;
	validatecfg(CT_CLI);

	stamp = get_timestamp(2024, 6, 15, 1, 30);
	hourstamp = get_timestamp(2024, 6, 15, 1, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)stamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)stamp);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10, 20, stamp);
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	showjson("eth0", 0, 'h', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	snprintf(expected, sizeof(expected), "\"created\":{\"date\":{\"year\":2024,\"month\":6,\"day\":15},\"timestamp\":%" PRIu64, stamp);
	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	snprintf(expected, sizeof(expected), "\"timestamp\":%" PRIu64, hourstamp);
	ck_assert_msg(strstr(buffer, expected) != NULL, "expected hour [%s] in output:\n%s", expected, buffer);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showxml_escapes_alias)
{
	/* <alias>Café&apos;s &quot;Guest &amp; IoT&quot; &lt;5G&gt;</alias> */
	const char *expected = "<alias>Café&apos;s &quot;Guest &amp; IoT&quot; &lt;5G&gt;</alias>";
	char buffer[2048];
	int ret, pipe, len;
	memset(&buffer, '\0', sizeof(buffer));

	alias_test_setup("Café's \"Guest & IoT\" <5G>");
	pipe = pipe_output();
	showxml("eth0", 'h', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showxml_strips_control_chars_in_alias)
{
	/* <alias>WAN<tab>backup\</alias> */
	const char *expected = "<alias>WAN\tbackup\\</alias>";
	char buffer[2048];
	int ret, pipe, len;
	memset(&buffer, '\0', sizeof(buffer));

	alias_test_setup("WAN\t\001backup\\");
	pipe = pipe_output();
	showxml("eth0", 'h', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showxml_percentile_average_total)
{
	const char *expected = "<average><rx_bytes_per_second>150</rx_bytes_per_second><tx_bytes_per_second>300</tx_bytes_per_second><total_bytes_per_second>451</total_bytes_per_second></average>";
	char buffer[2048];
	uint64_t entry;
	int ret, pipe, len;
	memset(&buffer, '\0', sizeof(buffer));

	entry = get_timestamp(2001, 1, 1, 0, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 30300, 60300, entry);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 60000, 120000, entry + 300);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)(entry + 300));
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	showxml("eth0", 'p', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

static void showxml_year_date_test_setup(void)
{
	uint64_t entry;
	int ret;

	entry = get_timestamp(2001, 6, 15, 12, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 1000, 2000, entry);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)entry);
	ck_assert_int_eq(ret, 1);
}

static void assert_showxml_year_entries_use_year_only_date(const char mode)
{
	char buffer[4096], years[512];
	const char *years_begin, *years_end;
	int ret, pipe, len, years_len;

	showxml_year_date_test_setup();

	pipe = pipe_output();
	showxml("eth0", mode, "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	buffer[len] = '\0';

	years_begin = strstr(buffer, "<years>");
	ck_assert_msg(years_begin != NULL, "expected <years> in mode '%c' output:\n%s", mode, buffer);
	years_end = strstr(years_begin, "</years>");
	ck_assert_msg(years_end != NULL, "expected </years> in mode '%c' output:\n%s", mode, buffer);

	years_len = (int)(years_end - years_begin);
	ck_assert_int_lt(years_len, (int)sizeof(years));
	memcpy(years, years_begin, (size_t)years_len);
	years[years_len] = '\0';

	ck_assert_msg(strstr(years, "<date><year>2001</year></date>") != NULL,
		"expected year-only date in mode '%c' <years>:\n%s", mode, years);
	ck_assert_msg(strstr(years, "<month>") == NULL,
		"mode '%c' <years> must not include month/day/time:\n%s", mode, years);
	ck_assert_msg(strstr(years, "<time>") == NULL,
		"mode '%c' <years> must not include month/day/time:\n%s", mode, years);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}

START_TEST(showxml_summary_year_entries_use_year_only_date)
{
	assert_showxml_year_entries_use_year_only_date('s');
}
END_TEST

START_TEST(showxml_all_year_entries_use_year_only_date)
{
	assert_showxml_year_entries_use_year_only_date('a');
}
END_TEST

START_TEST(showjson_escapes_alias)
{
	/* "alias":"Café's \"Guest & IoT\" <5G>", */
	const char *expected = "\"alias\":\"Café's \\\"Guest & IoT\\\" <5G>\",";
	char buffer[2048];
	int ret, pipe, len;
	memset(&buffer, '\0', sizeof(buffer));

	alias_test_setup("Café's \"Guest & IoT\" <5G>");
	pipe = pipe_output();
	showjson("eth0", 0, 'h', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

/* edge case: unescaped backslash or control char produces invalid JSON */
START_TEST(showjson_escapes_backslash_and_control_chars_in_alias)
{
	/* "alias":"WAN\u0009backup\\", */
	const char *expected = "\"alias\":\"WAN\\u0009backup\\\\\",";
	char buffer[2048];
	int ret, pipe, len;
	memset(&buffer, '\0', sizeof(buffer));

	alias_test_setup("WAN\tbackup\\");
	pipe = pipe_output();
	showjson("eth0", 0, 'h', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);

	ck_assert_msg(strstr(buffer, expected) != NULL, "expected [%s] in output:\n%s", expected, buffer);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

static int locale_uses_comma_decimal(void)
{
	char formatted[16];

	snprintf(formatted, sizeof(formatted), "%0.1f", 99.5);
	return strcmp(formatted, "99,5") == 0;
}

static int try_comma_decimal_locale(const char *name)
{
	if (setlocale(LC_ALL, name) == NULL) {
		return 0;
	}
	return locale_uses_comma_decimal();
}

static int generate_comma_decimal_locale(void)
{
	char localedir[256], localepath[320], cmd[640];
	struct stat st;

	create_testdir();
	snprintf(localedir, sizeof(localedir), "%s/locale", TESTDIR);
	if (stat(localedir, &st) != 0) {
		if (mkdir(localedir, 0755) != 0) {
			return 0;
		}
	}

	snprintf(localepath, sizeof(localepath), "%s/de_DE.UTF-8", localedir);
	if (stat(localepath, &st) != 0) {
		if (mkdir(localepath, 0755) != 0) {
			return 0;
		}
	}

	snprintf(cmd, sizeof(cmd), "localedef -i de_DE -f UTF-8 '%s' >/dev/null 2>&1", localepath);
	if (system(cmd) != 0) {
		return 0;
	}

	setenv("LOCPATH", localedir, 1);
	return try_comma_decimal_locale("de_DE.UTF-8");
}

static void require_comma_decimal_locale(void)
{
	const char *candidates[] = {
		"de_DE.UTF-8", "de_DE.utf8", "de_DE",
		"fi_FI.UTF-8", "fi_FI.utf8", "fi_FI",
		"fr_FR.UTF-8", "fr_FR.utf8", "fr_FR",
		NULL
	};
	int i;

	for (i = 0; candidates[i] != NULL; i++) {
		if (try_comma_decimal_locale(candidates[i])) {
			strncpy_nt(cfg.locale, candidates[i], 32);
			configlocale();
			ck_assert_msg(locale_uses_comma_decimal(), "configlocale() did not keep comma decimals for %s", candidates[i]);
			return;
		}
	}

	if (generate_comma_decimal_locale()) {
		strncpy_nt(cfg.locale, "de_DE.UTF-8", 32);
		configlocale();
		ck_assert_msg(locale_uses_comma_decimal(), "generated de_DE.UTF-8 locale did not use comma decimals");
		return;
	}

	ck_abort_msg("need a comma-decimal locale such as de_DE.UTF-8 to verify JSON number formatting");
}

static void assert_json_percent_uses_dot(const char *json, const char *key)
{
	char pattern[64];
	const char *p;

	snprintf(pattern, sizeof(pattern), "\"%s\":", key);
	p = strstr(json, pattern);
	ck_assert_msg(p != NULL, "missing %s in JSON output:\n%s", key, json);
	p += strlen(pattern);
	ck_assert_msg(isdigit((unsigned char)*p), "expected numeric %s in JSON output:\n%s", key, json);
	while (isdigit((unsigned char)*p)) {
		p++;
	}
	ck_assert_msg(*p == '.', "JSON %s must use '.' as the decimal separator, got '%c' in:\n%s", key, *p, json);
	ck_assert_msg(isdigit((unsigned char)p[1]), "JSON %s must include a decimal digit after '.', got:\n%s", key, json);
}

static void percentile_json_test_setup(void)
{
	uint64_t entry;
	int ret;

	entry = get_timestamp(2001, 1, 1, 0, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 30300, 60300, entry);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 60000, 120000, entry + 300);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)(entry + 300));
	ck_assert_int_eq(ret, 1);
}

START_TEST(showjson_percentile_uses_dot_decimals_in_comma_locale)
{
	char buffer[4096];
	int ret, pipe, len;

	require_comma_decimal_locale();
	percentile_json_test_setup();

	pipe = pipe_output();
	showjson("eth0", 0, 'p', "", "");
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	buffer[len] = '\0';

	assert_json_percent_uses_dot(buffer, "coverage_percentage");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_json_uses_dot_decimals_in_comma_locale)
{
	char buffer[4096];
	int ret, pipe, len;

	require_comma_decimal_locale();
	cfg.qmode = 10;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 1500, 1500, get_timestamp(2001, 1, 1, 0, 0));
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	ret = showalert("eth0", AO_Always_Output, AE_Always_Exit_0, AT_Year, AC_Total, 6000);
	ck_assert_int_eq(ret, 0);
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	buffer[len] = '\0';

	assert_json_percent_uses_dot(buffer, "used_percentage");
	assert_json_percent_uses_dot(buffer, "remaining_percentage");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_json_percentile_uses_dot_decimals_in_comma_locale)
{
	char buffer[4096];
	int ret, pipe, len;

	require_comma_decimal_locale();
	cfg.qmode = 10;
	percentile_json_test_setup();

	pipe = pipe_output();
	ret = showalert("eth0", AO_Always_Output, AE_Always_Exit_0, AT_Percentile, AC_Total, 10000);
	ck_assert_int_eq(ret, 0);
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_gt(len, 1);
	buffer[len] = '\0';

	assert_json_percent_uses_dot(buffer, "used_percentage");
	assert_json_percent_uses_dot(buffer, "remaining_percentage");
	assert_json_percent_uses_dot(buffer, "coverage_percentage");
	assert_json_percent_uses_dot(buffer, "over_limit_percentage");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_showdb_exists_for_invalid_interface)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i < 100; i++) {
		ret = db_addtraffic_dated("something", (uint64_t)i * 1234, (uint64_t)i * 2345, (uint64_t)i * 85000);
		ck_assert_int_eq(ret, 1);
	}

	ret = db_setupdated("something", (time_t)i * 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	showdb("nothing", 0, "", "");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_showjson_exists_for_invalid_interface)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i < 100; i++) {
		ret = db_addtraffic_dated("something", (uint64_t)i * 1234, (uint64_t)i * 2345, (uint64_t)i * 85000);
		ck_assert_int_eq(ret, 1);
	}

	ret = db_setupdated("something", (time_t)i * 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	showjson("nothing", 0, 'a', "", "");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_showxml_exists_for_invalid_interface)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i < 100; i++) {
		ret = db_addtraffic_dated("something", (uint64_t)i * 1234, (uint64_t)i * 2345, (uint64_t)i * 85000);
		ck_assert_int_eq(ret, 1);
	}

	ret = db_setupdated("something", (time_t)i * 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	showxml("nothing", 'a', "", "");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_outputs_do_not_crash_without_traffic)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("something", 0, 0, 85000);
	ck_assert_int_eq(ret, 1);

	ret = db_setupdated("something", 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	for (i = 0; i <= 4; i++) {
		cfg.ostyle = i;
		showdb("something", 0, "", "");
		showdb("something", 1, "", "");
		showdb("something", 2, "", "");
		showdb("something", 3, "", "");
		showdb("something", 4, "", "");
		showdb("something", 5, "", "");
		showdb("something", 6, "", "");
		showdb("something", 7, "", "");
		showdb("something", 9, "", "");
		showdb("something", 11, "", "");
		showdb("something", 12, "", "");
		showdb("something", 13, "", "");
	}

	xmlheader();
	showxml("something", 'd', "", "");
	showxml("something", 'm', "", "");
	showxml("something", 't', "", "");
	showxml("something", 'h', "", "");
	showxml("something", 'y', "", "");
	showxml("something", 'f', "", "");
	showxml("something", 's', "", "");
	showxml("something", 'a', "", "");

	xmlfooter();

	jsonheader(JSONVERSION);
	showjson("something", 0, 'd', "", "");
	showjson("something", 0, 'm', "", "");
	showjson("something", 0, 't', "", "");
	showjson("something", 0, 'h', "", "");
	showjson("something", 0, 'y', "", "");
	showjson("something", 0, 'f', "", "");
	showjson("something", 0, 'a', "", "");
	showjson("something", 1, 'a', "", "");
	showjson("something", 0, 's', "", "");
	jsonfooter();

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_outputs_do_not_crash_without_data)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	suppress_output();

	for (i = 0; i <= 4; i++) {
		cfg.ostyle = i;
		showdb("something", 0, "", "");
		showdb("something", 1, "", "");
		showdb("something", 2, "", "");
		showdb("something", 3, "", "");
		showdb("something", 4, "", "");
		showdb("something", 5, "", "");
		showdb("something", 6, "", "");
		showdb("something", 7, "", "");
		showdb("something", 9, "", "");
		showdb("something", 11, "", "");
		showdb("something", 12, "", "");
		showdb("something", 13, "", "");
	}

	xmlheader();
	showxml("something", 'd', "", "");
	showxml("something", 'm', "", "");
	showxml("something", 't', "", "");
	showxml("something", 'h', "", "");
	showxml("something", 'y', "", "");
	showxml("something", 'f', "", "");
	showxml("something", 's', "", "");
	showxml("something", 'a', "", "");

	xmlfooter();

	jsonheader(JSONVERSION);
	showjson("something", 0, 'd', "", "");
	showjson("something", 0, 'm', "", "");
	showjson("something", 0, 't', "", "");
	showjson("something", 0, 'h', "", "");
	showjson("something", 0, 'y', "", "");
	showjson("something", 0, 'f', "", "");
	showjson("something", 0, 'a', "", "");
	showjson("something", 1, 'a', "", "");
	showjson("something", 0, 's', "", "");
	jsonfooter();

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(database_outputs_do_not_crash_without_data_if_totals_are_wrong)
{
	int ret, i;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_settotal("something", 42, 84);
	ck_assert_int_eq(ret, 1);

	ret = db_setupdated("something", 85000);
	ck_assert_int_eq(ret, 1);

	suppress_output();

	for (i = 0; i <= 4; i++) {
		cfg.ostyle = i;
		showdb("something", 0, "", "");
		showdb("something", 1, "", "");
		showdb("something", 2, "", "");
		showdb("something", 3, "", "");
		showdb("something", 4, "", "");
		showdb("something", 5, "", "");
		showdb("something", 6, "", "");
		showdb("something", 7, "", "");
		showdb("something", 9, "", "");
		showdb("something", 11, "", "");
		showdb("something", 12, "", "");
	}

	xmlheader();
	showxml("something", 'd', "", "");
	showxml("something", 'm', "", "");
	showxml("something", 't', "", "");
	showxml("something", 'h', "", "");
	showxml("something", 'y', "", "");
	showxml("something", 'f', "", "");
	showxml("something", 's', "", "");
	showxml("something", 'a', "", "");

	xmlfooter();

	jsonheader(JSONVERSION);
	showjson("something", 0, 'd', "", "");
	showjson("something", 0, 'm', "", "");
	showjson("something", 0, 't', "", "");
	showjson("something", 0, 'h', "", "");
	showjson("something", 0, 'y', "", "");
	showjson("something", 0, 'f', "", "");
	showjson("something", 0, 'a', "", "");
	showjson("something", 1, 'a', "", "");
	showjson("something", 0, 's', "", "");
	jsonfooter();

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showbar_with_zero_len_is_nothing)
{
	int len;
	suppress_output();
	len = showbar(1, 2, 3, 0);
	ck_assert_int_eq(len, 0);
}
END_TEST

START_TEST(showbar_with_zero_max)
{
	int len;
	suppress_output();
	len = showbar(0, 0, 0, 10);
	ck_assert_int_eq(len, 0);
}
END_TEST

START_TEST(showbar_with_big_max_and_small_numbers)
{
	int len;
	suppress_output();
	len = showbar(1, 2, 1000, 10);
	ck_assert_int_eq(len, 0);
}
END_TEST

START_TEST(showbar_with_all_rx)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(1, 0, 1, 10);
	ck_assert_int_eq(len, 10);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  rrrrrrrrrr");
}
END_TEST

START_TEST(showbar_with_all_tx)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(0, 1, 1, 10);
	ck_assert_int_eq(len, 10);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  tttttttttt");
}
END_TEST

START_TEST(showbar_with_half_and_half)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(1, 1, 2, 10);
	ck_assert_int_eq(len, 10);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  rrrrrttttt");
}
END_TEST

START_TEST(showbar_with_one_tenth)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(1, 9, 10, 10);
	ck_assert_int_eq(len, 10);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  rttttttttt");
}
END_TEST

START_TEST(showbar_with_small_rx_shows_all_tx)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(1, 1000, 1001, 10);
	ck_assert_int_eq(len, 10);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  tttttttttt");
}
END_TEST

START_TEST(showbar_with_max_smaller_than_real_max)
{
	int len;
	suppress_output();
	len = showbar(1, 2, 1, 10);
	ck_assert_int_eq(len, 0);
}
END_TEST

START_TEST(showbar_with_half_and_half_of_half)
{
	int pipe, len;
	char buffer[512];
	memset(&buffer, '\0', sizeof(buffer));

	cfg.rxchar[0] = 'r';
	cfg.txchar[0] = 't';
	pipe = pipe_output();
	len = showbar(1, 1, 4, 12);
	ck_assert_int_eq(len, 6);
	fflush(stdout);

	len = (int)read(pipe, buffer, 512);
	ck_assert_str_eq(buffer, "  rrrttt");
}
END_TEST

START_TEST(importlegacydb_does_not_overwrite_existing_interface_data)
{
	int ret;
	disable_logprints();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	ret = importlegacydb("ethtest", TESTDBDIR);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(importlegacydb_can_detect_when_database_read_fails)
{
	int ret;
	disable_logprints();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethsomethingelse");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(create_zerosize_dbfile("ethtest"), 1);
	ck_assert_int_eq(create_zerosize_dbfile(".ethtest"), 1);

	ret = importlegacydb("ethtest", TESTDBDIR);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(importlegacydb_does_not_import_unsupported_legacy_version)
{
	int ret;
	DATA data;

	initdb(&data);
	disable_logprints();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "ethtest");
	data.totalrx = 123;
	data.totaltx = 321;
	data.day[0].used = 1;
	data.day[0].rx = 123;
	data.day[0].tx = 321;

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(write_legacy_dbfile(&data, TESTDBDIR"/ethtest", 2), 1);

	ret = importlegacydb("ethtest", TESTDBDIR);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_getinterfacecountbyname("ethtest"), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(importlegacydb_can_import_legacy_database)
{
	int ret, i;
	DATA data;
	interfaceinfo info;
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	initdb(&data);
	disable_logprints();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethsomethingelse");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 1);

	strcpy(data.interface, "ethtest");
	strcpy(data.nick, "still testing");
	data.totalrx = 123123123;
	data.totaltx = 321321321;
	data.totalrxk = 1;
	data.totaltxk = 2;
	data.currx = 456;
	data.curtx = 654;
	for (i = 0; i < 24; i++) {
		data.hour[i].date = 788911200 + 3600 * i;
		data.hour[i].rx = (uint64_t)(12 * (i + 1));
		data.hour[i].tx = (uint64_t)(23 * (i + 1));
	}
	for (i = 0; i < 30; i++) {
		data.day[i].date = 788911200 + 86400 * (29 - i);
		data.day[i].used = 1;
		data.day[i].rx = (uint64_t)(34 * i);
		data.day[i].tx = (uint64_t)(45 * i);
	}
	for (i = 0; i < 12; i++) {
		data.month[i].month = 788911200 + 2678400 * (11 - i);
		data.month[i].used = 1;
		data.month[i].rx = (uint64_t)(56 * i);
		data.month[i].tx = (uint64_t)(67 * i);
	}
	for (i = 0; i < 10; i++) {
		data.top10[i].date = 788911200 + 86400 * i;
		data.top10[i].used = 1;
		data.top10[i].rx = (uint64_t)(89 * (9 - i + 1));
		data.top10[i].tx = (uint64_t)(90 * (9 - i + 1));
	}

	ck_assert_int_eq(clean_testdbdir(), 1);
	ck_assert_int_eq(writedb(&data, "ethtest", TESTDBDIR, 1), 1);
	ck_assert_int_eq(check_dbfile_exists("ethtest", sizeof(DATA)), 1);

	ret = importlegacydb("ethtest", TESTDBDIR);
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 2);

	ret = (int)db_getinterfacecountbyname("ethtest");
	ck_assert_int_eq(ret, 1);

	ret = db_getinterfaceinfo("ethtest", &info);
	ck_assert_int_eq(ret, 1);

	ck_assert_str_eq(info.alias, data.nick);
	ck_assert_int_eq(info.active, data.active);
	ck_assert_int_eq(info.rxtotal, (data.totalrx * 1024 * 1024) + (uint64_t)(data.totalrxk * 1024));
	ck_assert_int_eq(info.txtotal, (data.totaltx * 1024 * 1024) + (uint64_t)(data.totaltxk * 1024));
	ck_assert_int_eq(info.rxcounter, data.currx);
	ck_assert_int_eq(info.txcounter, data.curtx);
	ck_assert_int_ge(info.created, data.created);
	ck_assert_int_ge(info.updated, data.lastupdated);

	ret = db_getdata(&datalist, &datainfo, "ethtest", "day", 0);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 30);
	datalist_i = datalist;
	i = 29;
	while (datalist_i != NULL) {
		ck_assert_int_eq(datalist_i->rx, data.day[i].rx * 1024 * 1024);
		ck_assert_int_eq(datalist_i->tx, data.day[i].tx * 1024 * 1024);
		datalist_i = datalist_i->next;
		i--;
	}
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "ethtest", "month", 0);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	datalist_i = datalist;
	i = 11;
	while (datalist_i != NULL) {
		ck_assert_int_eq(datalist_i->rx, data.month[i].rx * 1024 * 1024);
		ck_assert_int_eq(datalist_i->tx, data.month[i].tx * 1024 * 1024);
		datalist_i = datalist_i->next;
		i--;
	}
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "ethtest", "hour", 0);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 24);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		ck_assert_int_eq(datalist_i->rx, data.hour[i].rx * 1024);
		ck_assert_int_eq(datalist_i->tx, data.hour[i].tx * 1024);
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "ethtest", "top", 0);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		ck_assert_int_eq(datalist_i->rx, data.top10[i].rx * 1024 * 1024);
		ck_assert_int_eq(datalist_i->tx, data.top10[i].tx * 1024 * 1024);
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST


START_TEST(showalert_shows_nothing_with_none_type)
{
	int ret;

	defaultcfg();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 100, 200);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_None, AC_Total, 42);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_shows_nothing_in_json_with_none_type)
{
	int ret;

	defaultcfg();
	cfg.qmode = 10;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 100, 200);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_None, AC_Total, 42);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_can_alert_on_limit_and_show_things)
{
	int ret;

	defaultcfg();
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("something", "anything");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 1000, 2000);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Hour, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Day, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Month, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_RX, 2);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_TX, 4);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_Total, 5);
	ck_assert_int_eq(ret, 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_can_alert_on_limit_and_show_things_with_correct_return_value)
{
	int ret;

	defaultcfg();
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("something", "anything");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 1000, 2000);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Hour, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Day, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Month, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_RX, 2);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_TX, 4);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_Total, 5);
	ck_assert_int_eq(ret, 2);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_can_alert_on_limit_and_show_things_in_json)
{
	int ret;

	defaultcfg();
	cfg.qmode = 10;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("something", "anything");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 1000, 2000);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Hour, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Day, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Month, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 2500);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_RX, 2);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_TX, 4);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Percentile, AC_Total, 5);
	ck_assert_int_eq(ret, 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_can_alert_on_limit_and_show_things_in_json_with_correct_return_value)
{
	int ret;

	defaultcfg();
	cfg.qmode = 10;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("something", "anything");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 1000, 2000);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Hour, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Day, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Month, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 2500);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_RX, 2);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_TX, 4);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Percentile, AC_Total, 5);
	ck_assert_int_eq(ret, 2);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_limit_and_conditions_matter)
{
	int ret;

	defaultcfg();
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 100, 200);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 100);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 100);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 280);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 280);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 300);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 300);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_RX, 80);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_RX, 80);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_RX, 150);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_RX, 150);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 180);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 180);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 250);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 250);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 200);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 200);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_limit_and_conditions_matter_also_for_json_output)
{
	int ret;

	defaultcfg();
	cfg.qmode = 10;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("something");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("something", 100, 200);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 100);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 100);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 280);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 280);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_Total, 300);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_Total, 300);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_RX, 80);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_RX, 80);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_RX, 150);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_RX, 150);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 180);
	ck_assert_int_eq(ret, 1);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 180);
	ck_assert_int_eq(ret, 2);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 250);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 250);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 350);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_1_On_Limit, AT_Year, AC_TX, 200);
	ck_assert_int_eq(ret, 0);

	ret = showalert("something", AO_Always_Output, AE_Exit_2_On_Limit, AT_Year, AC_TX, 200);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

static int read_piped_output(const int pipefd, char *buffer, const size_t buflen)
{
	ssize_t n;

	memset(buffer, '\0', buflen);
	n = read(pipefd, buffer, buflen - 1);
	if (n < 0) {
		return (int)n;
	}
	buffer[n] = '\0';
	return (int)n;
}

START_TEST(showlist_does_not_estimate_completed_day)
{
	interfaceinfo ifaceinfo;
	uint64_t created, trafficstamp, updated;
	int ret, pipe, len;
	char buffer[8192];

	created = get_timestamp(2024, 6, 14, 12, 0);
	trafficstamp = get_timestamp(2024, 6, 14, 18, 0);
	updated = get_timestamp(2024, 6, 15, 0, 5);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)created);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10485760, 20971520, trafficstamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)updated);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &ifaceinfo);
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	showlist(&ifaceinfo, "day", "", "");
	fflush(stdout);
	len = read_piped_output(pipe, buffer, sizeof(buffer));
	ck_assert_int_gt(len, 1);
	ck_assert_msg(strstr(buffer, "estimated") == NULL, "completed day list should not print an estimate:\n%s", buffer);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showlist_does_not_estimate_begin_slice_before_current_day)
{
	interfaceinfo ifaceinfo;
	uint64_t created, updated;
	int ret, pipe, len;
	char buffer[8192];

	created = get_timestamp(2024, 6, 10, 12, 0);
	updated = get_timestamp(2024, 6, 15, 12, 0);
	cfg.listdays = 2;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)created);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10485760, 20971520, get_timestamp(2024, 6, 10, 18, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 11534336, 22020096, get_timestamp(2024, 6, 11, 18, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 12582912, 23068672, get_timestamp(2024, 6, 12, 18, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 13631488, 24117248, get_timestamp(2024, 6, 15, 11, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)updated);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &ifaceinfo);
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	showlist(&ifaceinfo, "day", "2024-06-10", "");
	fflush(stdout);
	len = read_piped_output(pipe, buffer, sizeof(buffer));
	ck_assert_int_gt(len, 1);
	ck_assert_msg(strstr(buffer, "estimated") == NULL, "historical --begin slice should not print an estimate:\n%s", buffer);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showlist_still_estimates_ongoing_day)
{
	interfaceinfo ifaceinfo;
	uint64_t created, trafficstamp, updated;
	int ret, pipe, len;
	char buffer[8192];

	created = get_timestamp(2024, 6, 14, 12, 0);
	trafficstamp = get_timestamp(2024, 6, 15, 11, 0);
	updated = get_timestamp(2024, 6, 15, 12, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)created);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10485760, 20971520, trafficstamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)updated);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &ifaceinfo);
	ck_assert_int_eq(ret, 1);

	pipe = pipe_output();
	showlist(&ifaceinfo, "day", "", "");
	fflush(stdout);
	len = read_piped_output(pipe, buffer, sizeof(buffer));
	ck_assert_int_gt(len, 1);
	ck_assert_msg(strstr(buffer, "estimated") != NULL, "ongoing day list should print an estimate:\n%s", buffer);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_does_not_estimate_completed_day)
{
	uint64_t created, trafficstamp, updated;
	int ret;

	created = get_timestamp(2024, 6, 14, 12, 0);
	trafficstamp = get_timestamp(2024, 6, 14, 18, 0);
	updated = get_timestamp(2024, 6, 15, 0, 5);
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)created);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10485760, 20971520, trafficstamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)updated);
	ck_assert_int_eq(ret, 1);

	/* 30 MiB used is under 40 MiB, but a 00:05 extrapolation of yesterday is 288x */
	ret = showalert("eth0", AO_Always_Output, AE_Exit_2_On_Estimate, AT_Day, AC_Total, 41943040);
	ck_assert_int_eq(ret, 0);

	ret = showalert("eth0", AO_Always_Output, AE_Exit_2_On_Limit, AT_Day, AC_Total_Estimate, 41943040);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(showalert_still_estimates_ongoing_day)
{
	uint64_t created, trafficstamp, updated;
	int ret;

	created = get_timestamp(2024, 6, 14, 12, 0);
	trafficstamp = get_timestamp(2024, 6, 15, 11, 0);
	updated = get_timestamp(2024, 6, 15, 12, 0);
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setcreation("eth0", (time_t)created);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10485760, 20971520, trafficstamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)updated);
	ck_assert_int_eq(ret, 1);

	/* 30 MiB used at noon estimates to about 60 MiB */
	ret = showalert("eth0", AO_Always_Output, AE_Exit_2_On_Estimate, AT_Day, AC_Total, 41943040);
	ck_assert_int_eq(ret, 2);

	ret = showalert("eth0", AO_Always_Output, AE_Exit_2_On_Limit, AT_Day, AC_Total_Estimate, 41943040);
	ck_assert_int_eq(ret, 2);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

void add_database_tests(Suite *s)
{
	TCase *tc_db = tcase_create("Database");
	tcase_add_checked_fixture(tc_db, setup, teardown);
	tcase_add_unchecked_fixture(tc_db, setup, teardown);
	tcase_add_test(tc_db, initdb_activates_database);
	tcase_add_test(tc_db, readdb_with_empty_file);
	tcase_add_test(tc_db, readdb_with_empty_file_and_backup);
	tcase_add_test(tc_db, readdb_with_nonexisting_file);
	tcase_add_test(tc_db, readdb_with_existing_dbfile);
	tcase_add_test(tc_db, readdb_with_existing_dbfile_and_max_name_length);
	tcase_add_test(tc_db, readdb_with_existing_dbfile_with_rename);
	tcase_add_test(tc_db, readdb_with_existing_dbfile_and_over_max_name_length);
	tcase_add_test(tc_db, validatedb_with_initdb);
	tcase_add_test(tc_db, validatedb_with_invalid_totals);
	tcase_add_test(tc_db, validatedb_with_top10_use);
	tcase_add_test(tc_db, validatedb_rejects_unsupported_legacy_version);
	tcase_add_test(tc_db, validatedb_rejects_invalid_hour_and_timestamps);
	tcase_add_test(tc_db, validatedb_rejects_kib_remainder_and_mib_overflow);
	tcase_add_test(tc_db, readdb_rejects_unsupported_legacy_version);
	tcase_add_test(tc_db, readdb_uses_backup_when_primary_has_unsupported_version);
	tcase_add_test(tc_db, readdb_rejects_backup_with_unsupported_legacy_version);
	tcase_add_test(tc_db, readdb_rejects_backup_with_newer_legacy_version);
	tcase_add_test(tc_db, database_outputs_do_not_crash);
	tcase_add_test(tc_db, jsondate_uses_utc_when_configured);
	tcase_add_test(tc_db, xmldate_uses_utc_when_configured);
	tcase_add_test(tc_db, showjson_uses_utc_timestamps_when_configured);
	tcase_add_test(tc_db, showxml_escapes_alias);
	tcase_add_test(tc_db, showxml_strips_control_chars_in_alias);
	tcase_add_test(tc_db, showxml_percentile_average_total);
	tcase_add_test(tc_db, showxml_summary_year_entries_use_year_only_date);
	tcase_add_test(tc_db, showxml_all_year_entries_use_year_only_date);
	tcase_add_test(tc_db, showjson_escapes_alias);
	tcase_add_test(tc_db, showjson_escapes_backslash_and_control_chars_in_alias);
	tcase_add_test(tc_db, showjson_percentile_uses_dot_decimals_in_comma_locale);
	tcase_add_test(tc_db, showalert_json_uses_dot_decimals_in_comma_locale);
	tcase_add_test(tc_db, showalert_json_percentile_uses_dot_decimals_in_comma_locale);
	tcase_add_exit_test(tc_db, database_showdb_exists_for_invalid_interface, 1);
	tcase_add_exit_test(tc_db, database_showjson_exists_for_invalid_interface, 1);
	tcase_add_exit_test(tc_db, database_showxml_exists_for_invalid_interface, 1);
	tcase_add_test(tc_db, database_outputs_do_not_crash_without_traffic);
	tcase_add_test(tc_db, database_outputs_do_not_crash_without_data);
	tcase_add_test(tc_db, database_outputs_do_not_crash_without_data_if_totals_are_wrong);
	tcase_add_test(tc_db, showbar_with_zero_len_is_nothing);
	tcase_add_test(tc_db, showbar_with_zero_max);
	tcase_add_test(tc_db, showbar_with_big_max_and_small_numbers);
	tcase_add_test(tc_db, showbar_with_all_rx);
	tcase_add_test(tc_db, showbar_with_all_tx);
	tcase_add_test(tc_db, showbar_with_half_and_half);
	tcase_add_test(tc_db, showbar_with_one_tenth);
	tcase_add_test(tc_db, showbar_with_small_rx_shows_all_tx);
	tcase_add_test(tc_db, showbar_with_max_smaller_than_real_max);
	tcase_add_test(tc_db, showbar_with_half_and_half_of_half);
	tcase_add_test(tc_db, importlegacydb_does_not_overwrite_existing_interface_data);
	tcase_add_test(tc_db, importlegacydb_can_detect_when_database_read_fails);
	tcase_add_test(tc_db, importlegacydb_does_not_import_unsupported_legacy_version);
	tcase_add_test(tc_db, importlegacydb_can_import_legacy_database);
	tcase_add_test(tc_db, showalert_shows_nothing_with_none_type);
	tcase_add_test(tc_db, showalert_shows_nothing_in_json_with_none_type);
	tcase_add_test(tc_db, showalert_can_alert_on_limit_and_show_things);
	tcase_add_test(tc_db, showalert_can_alert_on_limit_and_show_things_with_correct_return_value);
	tcase_add_test(tc_db, showalert_can_alert_on_limit_and_show_things_in_json);
	tcase_add_test(tc_db, showalert_can_alert_on_limit_and_show_things_in_json_with_correct_return_value);
	tcase_add_test(tc_db, showalert_limit_and_conditions_matter);
	tcase_add_test(tc_db, showalert_limit_and_conditions_matter_also_for_json_output);
	tcase_add_test(tc_db, showlist_does_not_estimate_completed_day);
	tcase_add_test(tc_db, showlist_does_not_estimate_begin_slice_before_current_day);
	tcase_add_test(tc_db, showlist_still_estimates_ongoing_day);
	tcase_add_test(tc_db, showalert_does_not_estimate_completed_day);
	tcase_add_test(tc_db, showalert_still_estimates_ongoing_day);
	suite_add_tcase(s, tc_db);
}

static int write_legacy_dbfile(DATA *data, const char *filename, int version)
{
	FILE *testdb;
	int saved_version;

	saved_version = data->version;
	data->version = version;

	if ((testdb = fopen(filename, "w")) == NULL) {
		data->version = saved_version;
		return 0;
	}

	if (fwrite(data, sizeof(DATA), 1, testdb) != 1) {
		fclose(testdb);
		data->version = saved_version;
		return 0;
	}

	fclose(testdb);
	data->version = saved_version;
	return 1;
}

int writedb(DATA *data, const char *iface, const char *dirname, int newdb)
{
	FILE *testdb;
	char file[512], backup[512];

	snprintf(file, 512, "%s/%s", dirname, iface);
	snprintf(backup, 512, "%s/.%s", dirname, iface);

	/* try to make backup of old data if this isn't a new database */
	if (!newdb && !backupdb(file, backup)) {
		snprintf(errorstring, 1024, "Unable to create database backup \"%s\".", backup);
		printe(PT_Error);
		return 0;
	}

	/* make sure version stays correct */
	data->version = LEGACYDBVERSION;

	if ((testdb = fopen(file, "w")) == NULL) {
		snprintf(errorstring, 1024, "Unable to open database \"%s\" for writing: %s", file, strerror(errno));
		printe(PT_Error);
		return 0;
	}

	/* update timestamp when not merging */
	if (newdb != 2) {
		data->lastupdated = time(NULL);
	}

	if (fwrite(data, sizeof(DATA), 1, testdb) == 0) {
		snprintf(errorstring, 1024, "Unable to write database \"%s\": %s", file, strerror(errno));
		printe(PT_Error);
		fclose(testdb);
		return 0;
	} else {
		if (debug) {
			printf("db: Database \"%s\" saved.\n", file);
		}
		fclose(testdb);
		if ((newdb) && (noexit == 0)) {
			snprintf(errorstring, 1024, "-> A new database has been created.");
			printe(PT_Info);
		}
	}

	return 1;
}

int backupdb(const char *current, const char *backup)
{
	FILE *bf;
	int c, b, bytes;
	char buffer[512];

	/* from */
	if ((c = open(current, O_RDONLY)) == -1) {
		return 0;
	}

	/* to, fopen() in order to get file mode bits correctly */
	if ((bf = fopen(backup, "w")) == NULL) {
		close(c);
		return 0;
	}
	b = fileno(bf);

	/* copy data */
	while ((bytes = (int)read(c, buffer, sizeof(buffer))) > 0) {
		if (write(b, buffer, (size_t)bytes) < 0) {
			close(c);
			fclose(bf);
			return 0;
		}
	}

	close(c);
	fclose(bf);

	return 1;
}
