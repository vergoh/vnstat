#include "common.h"
#include "vnstat_tests.h"
#include "dbmerge_tests.h"
#include "dbsql.h"
#include "dbmerge.h"
#include "cfg.h"
#include "fs.h"

static int count_open_fds(void)
{
	DIR *dir;
	struct dirent *di;
	int count = 0;
	const char *fdpath = "/proc/self/fd";

	if (!direxists(fdpath)) {
		fdpath = "/dev/fd";
	}

	dir = opendir(fdpath);
	ck_assert_ptr_ne(dir, NULL);
	while ((di = readdir(dir)) != NULL) {
		if (di->d_name[0] != '.') {
			count++;
		}
	}
	closedir(dir);

	/* opendir() itself occupies one descriptor while counting */
	return count - 1;
}

static void create_file_db(const char *path, const char *iface, const uint64_t rx, const uint64_t tx, const uint64_t timestamp)
{
	ck_assert_ptr_eq(db, NULL);
	ck_assert_int_eq(db_open_filename(path, 1, 0), 1);
	if (iface != NULL && strlen(iface) > 0) {
		ck_assert_int_eq(db_addinterface(iface), 1);
		if (rx > 0 || tx > 0) {
			ck_assert_int_eq(db_addtraffic_dated(iface, rx, tx, timestamp), 1);
		}
	}
	ck_assert_int_eq(db_close(), 1);
	ck_assert_ptr_eq(db, NULL);
}

static void write_file(const char *path, const char *contents)
{
	FILE *fp;

	fp = fopen(path, "w");
	ck_assert_ptr_ne(fp, NULL);
	if (contents != NULL && strlen(contents) > 0) {
		ck_assert_int_gt(fprintf(fp, "%s", contents), 0);
	}
	ck_assert_int_eq(fclose(fp), 0);
}

START_TEST(mergedata_with_unsupported_table)
{
    suppress_output();
	ck_assert_int_eq(mergedata("unsupported", 1, 2, 3, 1234), 0);
}
END_TEST

START_TEST(mergedata_with_zero_timestamp)
{
    suppress_output();
	ck_assert_int_eq(mergedata("top", 1, 2, 3, 0), 0);
}
END_TEST

START_TEST(mergedata_with_ifaceid_not_in_database)
{
	int ret;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);

    suppress_output();
	ck_assert_int_eq(mergedata("top", 1, 2, 3, 1234), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergedata_with_can_insert_data)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ck_assert_int_ne(cfg.hourlydays, 0);

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);

    ret = db_addinterface("eth0");
    ck_assert_int_eq(ret, 1);

    suppress_output();
    ret = mergedata("hour", 1, 2, 3, 97200);
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
    ck_assert_int_eq(datalist->rx, 2);
    ck_assert_int_eq(datalist->tx, 3);
    ck_assert_int_eq(datalist->timestamp, 97200);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergedata_keeps_utc_hour_on_non_utc_host)
{
	int ret;
	uint64_t stamp, hourstamp;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	stamp = get_timestamp(2024, 6, 15, 1, 30);
	hourstamp = get_timestamp(2024, 6, 15, 1, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	suppress_output();
	ret = mergedata("hour", 1, 2, 3, (time_t)stamp);
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datalist->rx, 2);
	ck_assert_int_eq(datalist->tx, 3);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstamp);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergedata_with_can_merge_data)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ck_assert_int_ne(cfg.hourlydays, 0);

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);

    ret = db_addinterface("eth0");
    ck_assert_int_eq(ret, 1);

    ret = db_addtraffic_dated("eth0", 2, 3, 97200);
    ck_assert_int_eq(ret, 1);

    suppress_output();
    ret = mergedata("hour", 1, 2, 3, 97200);
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
    ck_assert_int_eq(datalist->rx, 4);
    ck_assert_int_eq(datalist->tx, 6);
    ck_assert_int_eq(datalist->timestamp, 97200);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_without_source_interface_existing)
{
	int ret;
    sqlite3 *srcdb = NULL, *dstdb = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    srcdb = db;

    db = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    dstdb = db;

    suppress_output();
    ret = mergeinterface(srcdb, "eth0", dstdb, "eth0");
    ck_assert_int_eq(ret, 0);

    db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

    db = dstdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_without_source_data)
{
	int ret;
    sqlite3 *srcdb = NULL, *dstdb = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    srcdb = db;
    ret = db_addinterface("eth0");
    ck_assert_int_eq(ret, 1);

    db = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    dstdb = db;

    ret = mergeinterface(srcdb, "eth0", dstdb, "eth0");
    ck_assert_int_eq(ret, 1);

    db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

    db = dstdb;
    ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 1);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_with_source_data)
{
	int ret;
    sqlite3 *srcdb = NULL, *dstdb = NULL;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    srcdb = db;
    ret = db_addinterface("eth0");
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("eth0", 23, 45, 1737835200);
    ck_assert_int_eq(ret, 1);

    db = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    dstdb = db;

    ret = mergeinterface(srcdb, "eth0", dstdb, "em1");
    ck_assert_int_eq(ret, 1);

    db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

    db = dstdb;
    ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 0);
    ck_assert_int_eq(db_getinterfacecountbyname("em1"), 1);
	ret = db_getdata(&datalist, &datainfo, "em1", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
    ck_assert_int_eq(datalist->rx, 23);
    ck_assert_int_eq(datalist->tx, 45);
    ck_assert_int_eq(datalist->timestamp, 1737835200);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_with_source_and_destination_data)
{
	int ret;
    sqlite3 *srcdb = NULL, *dstdb = NULL;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;
    interfaceinfo info;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    srcdb = db;
    ret = db_addinterface("em2");
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("em2", 1, 1, 1499997600);
    ck_assert_int_eq(ret, 1);
    ret = db_addinterface("eth1");
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("eth1", 2, 3, 1499997600);
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("eth1", 23, 45, 1649998800);
    ck_assert_int_eq(ret, 1);
    ret = db_setcreation("eth1", 1499997600);
    ck_assert_int_eq(ret, 1);
    ret = db_setalias("eth1", "Fast");
    ck_assert_int_eq(ret, 1);

    db = NULL;

	ret = db_open_rw(1);
    ck_assert_int_eq(ret, 1);
    dstdb = db;
    ret = db_addinterface("em2");
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("em2", 45, 67, 1649998800);
    ck_assert_int_eq(ret, 1);
    ret = db_addtraffic_dated("em2", 67, 89, 1737835200);
    ck_assert_int_eq(ret, 1);
    ret = db_setcreation("em2", 1649998800);
    ck_assert_int_eq(ret, 1);

    ret = mergeinterface(srcdb, "eth1", dstdb, "em2");
    ck_assert_int_eq(ret, 1);

    db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

    db = dstdb;
    ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 0);
    ck_assert_int_eq(db_getinterfacecountbyname("eth1"), 0);
    ck_assert_int_eq(db_getinterfacecountbyname("em2"), 1);
    ret = db_getinterfaceinfo("em2", &info);
    ck_assert_int_eq(ret, 1);
    ck_assert_str_eq(info.alias, "Fast");
    ck_assert_int_eq(info.created, 1499997600);
	ret = db_getdata(&datalist, &datainfo, "em2", "hour", 5);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 3);
    ck_assert_int_eq(datalist->rx, 2);
    ck_assert_int_eq(datalist->tx, 3);
    ck_assert_int_eq(datalist->timestamp, 1499997600);
    ck_assert_ptr_ne(datalist->next, NULL);
    ck_assert_int_eq(datalist->next->rx, 68);
    ck_assert_int_eq(datalist->next->tx, 112);
    ck_assert_int_eq(datalist->next->timestamp, 1649998800);
    ck_assert_ptr_ne(datalist->next->next, NULL);
    ck_assert_int_eq(datalist->next->next->rx, 67);
    ck_assert_int_eq(datalist->next->next->tx, 89);
    ck_assert_int_eq(datalist->next->next->timestamp, 1737835200);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_rolls_back_new_destination_on_source_data_failure)
{
	int ret;
	sqlite3 *srcdb = NULL, *dstdb = NULL;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	srcdb = db;
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 23, 45, 1737835200);
	ck_assert_int_eq(ret, 1);
	ret = db_exec("DROP TABLE fiveminute");
	ck_assert_int_eq(ret, 1);

	db = NULL;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	dstdb = db;

	suppress_output();
	ret = mergeinterface(srcdb, "eth0", dstdb, "em1");
	ck_assert_int_eq(ret, 0);

	ck_assert_int_eq(sqlite3_get_autocommit(dstdb), 1);

	db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

	db = dstdb;
	ck_assert_int_eq(db_getinterfacecountbyname("em1"), 0);
	ck_assert_int_eq(db_getinterfacecount(), 0);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(mergeinterface_rolls_back_existing_destination_on_source_data_failure)
{
	int ret;
	sqlite3 *srcdb = NULL, *dstdb = NULL;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;
	interfaceinfo info;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	srcdb = db;
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 23, 45, 1737835200);
	ck_assert_int_eq(ret, 1);
	ret = db_exec("DROP TABLE hour");
	ck_assert_int_eq(ret, 1);

	db = NULL;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	dstdb = db;
	ret = db_addinterface("em1");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("em1", 10, 20, 1649998800);
	ck_assert_int_eq(ret, 1);
	ret = db_settotal("em1", 10, 20);
	ck_assert_int_eq(ret, 1);

	suppress_output();
	ret = mergeinterface(srcdb, "eth0", dstdb, "em1");
	ck_assert_int_eq(ret, 0);

	ck_assert_int_eq(sqlite3_get_autocommit(dstdb), 1);

	db = srcdb;
	ret = db_close();
	ck_assert_int_eq(ret, 1);

	db = dstdb;
	ck_assert_int_eq(db_getinterfacecountbyname("em1"), 1);
	ret = db_getinterfaceinfo("em1", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 10);
	ck_assert_int_eq(info.txtotal, 20);
	ret = db_getdata(&datalist, &datainfo, "em1", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datalist->rx, 10);
	ck_assert_int_eq(datalist->tx, 20);
	ck_assert_int_eq(datalist->timestamp, 1649998800);
	dbdatalistfree(&datalist);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(dbmerge_zero_byte_destination_does_not_exit)
{
	int ret;
	char srcfile[512], dstfile[512];

	ck_assert_int_eq(clean_testdbdir(), 1);
	snprintf(srcfile, 512, "%s/src.db", TESTDBDIR);
	snprintf(dstfile, 512, "%s/dst.db", TESTDBDIR);
	create_file_db(srcfile, "eth0", 23, 45, 1737835200);
	write_file(dstfile, NULL);

	suppress_output();
	ret = dbmerge(srcfile, "eth0", dstfile, "eth0", 0);
	ck_assert_int_eq(ret, 1);
	ck_assert_ptr_eq(db, NULL);
	ck_assert_int_eq(check_dbfile_exists("dst.db", 0), 1);

	ret = dbmerge(srcfile, "eth0", dstfile, "eth0", 1);
	ck_assert_int_eq(ret, 1);
	ck_assert_ptr_eq(db, NULL);

	ck_assert_int_eq(db_open_filename(dstfile, 0, 1), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 1);
	ck_assert_int_eq(db_close(), 1);
}
END_TEST

START_TEST(dbmerge_closes_source_when_destination_open_fails)
{
	int ret, fd_before, fd_after, pipe, len;
	char srcfile[512], dstfile[512], buffer[1024];

	ck_assert_int_eq(clean_testdbdir(), 1);
	snprintf(srcfile, 512, "%s/src.db", TESTDBDIR);
	snprintf(dstfile, 512, "%s/dst.db", TESTDBDIR);
	create_file_db(srcfile, "eth0", 23, 45, 1737835200);
	write_file(dstfile, "this is not a sqlite database\n");

	memset(&buffer, '\0', sizeof(buffer));
	pipe = pipe_output();
	fd_before = count_open_fds();
	ret = dbmerge(srcfile, "", dstfile, "", 1);
	fflush(stdout);
	len = (int)read(pipe, buffer, sizeof(buffer) - 1);
	ck_assert_int_ge(len, 0);
	fd_after = count_open_fds();

	ck_assert_int_eq(ret, 0);
	ck_assert_ptr_eq(db, NULL);
	ck_assert_int_eq(fd_after, fd_before);
	ck_assert_msg(strstr(buffer, "Failed to open destination database") != NULL, "expected destination open error in output:\n%s", buffer);
	ck_assert_msg(strstr(buffer, ": Success") == NULL, "destination open error used strerror(errno) success text:\n%s", buffer);
}
END_TEST

START_TEST(dbmerge_closes_handles_when_destination_iflist_fails)
{
	int ret, fd_before, fd_after, pipefd;
	char srcfile[512], dstfile[512];

	ck_assert_int_eq(clean_testdbdir(), 1);
	snprintf(srcfile, 512, "%s/src.db", TESTDBDIR);
	snprintf(dstfile, 512, "%s/dst.db", TESTDBDIR);
	create_file_db(srcfile, "eth0", 23, 45, 1737835200);
	create_file_db(dstfile, "em1", 0, 0, 0);

	ck_assert_int_eq(db_open_filename(dstfile, 0, 0), 1);
	ck_assert_int_eq(db_exec("DROP TABLE interface"), 1);
	ck_assert_int_eq(db_close(), 1);

	/* keep stdout open so descriptor counts stay comparable across libc versions */
	pipefd = pipe_output();
	fd_before = count_open_fds();
	ret = dbmerge(srcfile, "", dstfile, "", 1);
	fd_after = count_open_fds();
	close(pipefd);

	ck_assert_int_eq(ret, 0);
	ck_assert_ptr_eq(db, NULL);
	ck_assert_int_eq(fd_after, fd_before);
}
END_TEST

void add_dbmerge_tests(Suite *s)
{
	TCase *tc_dbmerge = tcase_create("DB Merge");
	tcase_add_checked_fixture(tc_dbmerge, setup, teardown);
	tcase_add_unchecked_fixture(tc_dbmerge, setup, teardown);

    tcase_add_test(tc_dbmerge, mergedata_with_unsupported_table);
    tcase_add_test(tc_dbmerge, mergedata_with_zero_timestamp);
    tcase_add_test(tc_dbmerge, mergedata_with_ifaceid_not_in_database);
    tcase_add_test(tc_dbmerge, mergedata_with_can_insert_data);
    tcase_add_test(tc_dbmerge, mergedata_keeps_utc_hour_on_non_utc_host);
    tcase_add_test(tc_dbmerge, mergedata_with_can_merge_data);
    tcase_add_test(tc_dbmerge, mergeinterface_without_source_interface_existing);
    tcase_add_test(tc_dbmerge, mergeinterface_without_source_data);
    tcase_add_test(tc_dbmerge, mergeinterface_with_source_data);
    tcase_add_test(tc_dbmerge, mergeinterface_with_source_and_destination_data);
    tcase_add_test(tc_dbmerge, mergeinterface_rolls_back_new_destination_on_source_data_failure);
    tcase_add_test(tc_dbmerge, mergeinterface_rolls_back_existing_destination_on_source_data_failure);
    tcase_add_test(tc_dbmerge, dbmerge_zero_byte_destination_does_not_exit);
    tcase_add_test(tc_dbmerge, dbmerge_closes_source_when_destination_open_fails);
    tcase_add_test(tc_dbmerge, dbmerge_closes_handles_when_destination_iflist_fails);

	suite_add_tcase(s, tc_dbmerge);
}
