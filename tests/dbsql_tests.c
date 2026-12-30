#include "common.h"
#include "vnstat_tests.h"
#include "dbsql_tests.h"
#include "dbsql.h"
#include "misc.h"
#include "cfg.h"

START_TEST(db_close_does_no_harm_when_db_is_already_closed)
{
	int ret;

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_open_rw_can_create_database_if_file_does_not_exist)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_open_ro_cannot_create_a_database)
{
	int ret;

	suppress_output();

	ret = db_open_ro();
	ck_assert_int_eq(ret, 0);
}
END_TEST

START_TEST(db_getinfo_fails_with_no_open_db)
{
	suppress_output();

	ck_assert_int_eq(strlen(db_getinfo("foofoo")), 0);
}
END_TEST

START_TEST(db_getinfo_fails_with_nonexisting_name)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_str_eq(db_getinfo("broken_name"), "");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinfo_can_get_dbversion)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_str_eq(db_getinfo("dbversion"), SQLDBVERSION);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinfo_fails_with_no_open_db)
{
	suppress_output();

	ck_assert_int_eq(db_setinfo("foo", "bar", 0), 0);
	ck_assert_int_eq(db_setinfo("foo", "bar", 1), 0);
}
END_TEST

START_TEST(db_setinfo_can_set_infos)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setinfo("foo", "bar", 1), 1);
	ck_assert_str_eq(db_getinfo("foo"), "bar");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinfo_can_update_infos)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setinfo("foo", "bar", 1), 1);
	ck_assert_str_eq(db_getinfo("foo"), "bar");

	ck_assert_int_eq(db_setinfo("foo", "qux", 0), 1);
	ck_assert_str_eq(db_getinfo("foo"), "qux");

	ck_assert_int_eq(db_setinfo("foo", "quux", 1), 1);
	ck_assert_str_eq(db_getinfo("foo"), "quux");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinfo_can_not_update_nonexisting_name)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setinfo("foo", "bar", 1), 1);
	ck_assert_str_eq(db_getinfo("foo"), "bar");

	ck_assert_int_eq(db_setinfo("bar", "qux", 0), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinfo_can_insert_when_formatted_sql_exceeds_128_bytes)
{
	int ret;
	char name[41];
	char value[46];

	/* UPDATE fits in sql[128] (38+40+45=123), but INSERT is 46+40+45=131 bytes.
	 * sqlite3_snprintf(512, sql, ...) then writes past the 128-byte stack buffer. */
	memset(name, 'n', sizeof(name) - 1);
	name[sizeof(name) - 1] = '\0';
	memset(value, 'v', sizeof(value) - 1);
	value[sizeof(value) - 1] = '\0';

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setinfo(name, value, 1), 1);
	ck_assert_str_eq(db_getinfo(name), value);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinfo_can_insert_when_quoted_sql_exceeds_128_bytes)
{
	int ret;
	char name[21];
	char value[23];

	/* %q doubles each apostrophe: UPDATE is 38+40+44=122, INSERT is 46+40+44=130 */
	memset(name, '\'', sizeof(name) - 1);
	name[sizeof(name) - 1] = '\0';
	memset(value, '\'', sizeof(value) - 1);
	value[sizeof(value) - 1] = '\0';

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setinfo(name, value, 1), 1);
	ck_assert_str_eq(db_getinfo(name), value);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_with_no_traffic_does_nothing)
{
	suppress_output();

	ck_assert_int_eq(db_addtraffic("eth0", 0, 0), 0);
}
END_TEST

START_TEST(db_addtraffic_can_add_traffic_and_interfaces)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 0, 0), 1);
	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);
	ck_assert_int_eq(db_addtraffic("eth1", 56, 78), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_can_add_traffic_and_interfaces_utc)
{
	int ret;

	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 0, 0), 1);
	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);
	ck_assert_int_eq(db_addtraffic("eth1", 56, 78), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_adds_traffic_to_different_data_types)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 123, 456), 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_does_not_add_traffic_to_disabled_data_types)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.fiveminutehours = 0;
	cfg.hourlydays = 0;
	cfg.dailydays = 0;
	cfg.monthlymonths = 0;
	cfg.yearlyyears = 0;
	cfg.topdayentries = 0;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 1, 1), 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_dated_does_not_touch_updated_time)
{
	int ret;
	interfaceinfo info;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth0", 1, 1);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 1);
	ck_assert_int_eq(info.txtotal, 1);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);

	ret = db_addtraffic_dated("eth0", 1, 1, 1000);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 2);
	ck_assert_int_eq(info.txtotal, 2);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);

	ret = db_addtraffic_dated("eth0", 1, 1, 2100000000);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 3);
	ck_assert_int_eq(info.txtotal, 3);
	ck_assert_int_lt(info.updated, 2100000000);

	ret = db_addtraffic_dated("eth0", 1, 1, 1000);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 4);
	ck_assert_int_eq(info.txtotal, 4);
	ck_assert_int_lt(info.updated, 2100000000);

	ret = db_addtraffic("eth0", 1, 1);
	ck_assert_int_eq(ret, 1);
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 5);
	ck_assert_int_eq(info.txtotal, 5);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setactive_fails_with_no_open_db)
{
	suppress_output();

	ck_assert_int_eq(db_setactive("eth0", 0), 0);
	ck_assert_int_eq(db_setactive("eth0", 1), 0);
}
END_TEST

START_TEST(db_setactive_fails_if_interface_does_not_exist_in_database)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setactive("eth0", 0), 0);
	ck_assert_int_eq(db_setactive("eth0", 1), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setactive_can_change_interface_activity_status)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 0, 0), 1);
	ck_assert_int_eq(db_setactive("eth0", 0), 1);
	ck_assert_int_eq(db_setactive("eth0", 1), 1);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);
	ck_assert_int_eq(db_setactive("eth0", 0), 1);
	ck_assert_int_eq(db_setactive("eth0", 1), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setalias_fails_with_no_open_db)
{
	suppress_output();

	ck_assert_int_eq(db_setalias("eth0", "The Internet"), 0);
}
END_TEST

START_TEST(db_setalias_fails_if_interface_does_not_exist_in_database)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setalias("eth0", "The Internet"), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setalias_can_change_interface_alias)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 0, 0), 1);
	ck_assert_int_eq(db_setalias("eth0", "The Internet"), 1);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);
	ck_assert_int_eq(db_setalias("eth0", "The Internet"), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setupdated_fails_with_no_open_db)
{
	suppress_output();

	ck_assert_int_eq(db_setupdated("eth0", 123456), 0);
}
END_TEST

START_TEST(db_setupdated_fails_if_interface_does_not_exist_in_database)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_setupdated("eth0", 123456), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setupdated_can_change_updated)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);
	ck_assert_int_eq(db_setupdated("eth0", 123456), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addinterface_fails_with_no_open_db)
{
	int ret;

	suppress_output();

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 0);
}
END_TEST

START_TEST(db_addinterface_can_add_interfaces)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addinterface_can_not_add_same_interface_twice)
{
	int ret;

	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 0);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeinterface_knows_if_interface_exists)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_removeinterface("eth0");
	ck_assert_int_eq(ret, 0);
	ret = db_removeinterface("nothing");
	ck_assert_int_eq(ret, 0);
	ret = db_removeinterface("");
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeinterface_can_remove_interfaces)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth2");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_getinterfacecount(), 3);
	ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth1"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth2"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth3"), 0);

	ret = db_removeinterface("eth1");
	ck_assert_int_eq(ret, 1);
	ret = db_removeinterface("nothing");
	ck_assert_int_eq(ret, 0);
	ret = db_removeinterface("");
	ck_assert_int_eq(ret, 0);

	ck_assert_int_eq(db_getinterfacecount(), 2);
	ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth1"), 0);
	ck_assert_int_eq(db_getinterfacecountbyname("eth2"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth3"), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_renameinterface_knows_if_interface_exists)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_renameinterface("eth0", "eth1");
	ck_assert_int_eq(ret, 0);
	ret = db_renameinterface("nothing", "something");
	ck_assert_int_eq(ret, 0);
	ret = db_renameinterface("", "");
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_renameinterface_can_rename_interfaces)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth2");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_getinterfacecount(), 3);
	ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth1"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth2"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth3"), 0);

	suppress_output();

	ret = db_renameinterface("eth0", "eth1");
	ck_assert_int_eq(ret, 0);
	ret = db_renameinterface("eth2", "eth3");
	ck_assert_int_eq(ret, 1);
	ret = db_renameinterface("eth1", "eth2");
	ck_assert_int_eq(ret, 1);
	ret = db_renameinterface("eth0", "");
	ck_assert_int_eq(ret, 0);
	ret = db_renameinterface("eth0", "eth1");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_getinterfacecount(), 3);
	ck_assert_int_eq(db_getinterfacecountbyname("eth0"), 0);
	ck_assert_int_eq(db_getinterfacecountbyname("eth1"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth2"), 1);
	ck_assert_int_eq(db_getinterfacecountbyname("eth3"), 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfacecount_counts_interfaces)
{
	int ret;

	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 0);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 0);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 2);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfacecountbyname_counts_interfaces)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth3");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecountbyname("foo");
	ck_assert_int_eq(ret, 0);

	ret = (int)db_getinterfacecountbyname("eth0");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecountbyname("eth1");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecountbyname("eth2");
	ck_assert_int_eq(ret, 0);

	ret = (int)db_getinterfacecountbyname("");
	ck_assert_int_eq(ret, 3);

	ret = (int)db_getinterfacecountbyname("eth0+eth1");
	ck_assert_int_eq(ret, 2);

	ret = (int)db_getinterfacecountbyname("eth0+eth1+eth3");
	ck_assert_int_eq(ret, 3);

	ret = (int)db_getinterfacecountbyname("eth0+eth1+eth2");
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getcounters_with_no_interface)
{
	int ret;
	uint64_t rx, tx;

	rx = tx = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_getcounters("eth0", &rx, &tx);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(rx, 0);
	ck_assert_int_eq(tx, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setcounters_with_no_interface)
{
	int ret;
	uint64_t rx, tx;

	rx = tx = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_setcounters("eth0", 2, 2);
	ck_assert_int_eq(ret, 0);

	ret = db_getcounters("eth0", &rx, &tx);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(rx, 0);
	ck_assert_int_eq(tx, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_interface_info_manipulation)
{
	int ret;
	uint64_t rx, tx, c;
	interfaceinfo info;

	rx = tx = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_getcounters("eth0", &rx, &tx);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(rx, 0);
	ck_assert_int_eq(tx, 0);

	ret = db_setcounters("eth0", 2, 2);
	ck_assert_int_eq(ret, 1);

	ret = db_getcounters("eth0", &rx, &tx);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(rx, 2);
	ck_assert_int_eq(tx, 2);

	ret = db_settotal("eth1", 42, 24);
	ck_assert_int_eq(ret, 1);

	c = (uint64_t)time(NULL) - 100;
	ret = db_setcreation("eth1", (time_t)c);

	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.active, 1);
	ck_assert_int_eq(info.rxcounter, 2);
	ck_assert_int_eq(info.txcounter, 2);
	ck_assert_int_eq(info.rxtotal, 0);
	ck_assert_int_eq(info.txtotal, 0);
	ck_assert_int_ne(info.created, 0);

	ck_assert_int_eq(db_setactive("eth1", 0), 1);
	ck_assert_int_eq(db_setupdated("eth1", 0), 1);

	ret = db_getinterfaceinfo("eth1", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.active, 0);
	ck_assert_int_eq(info.rxcounter, 0);
	ck_assert_int_eq(info.txcounter, 0);
	ck_assert_int_eq(info.rxtotal, 42);
	ck_assert_int_eq(info.txtotal, 24);
	ck_assert_int_eq((uint64_t)info.created, c);
	ck_assert_int_eq((uint64_t)info.updated, 0);

	ck_assert_int_eq(db_setupdated("eth1", 123456), 1);

	ret = db_getinterfaceinfo("eth1", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.active, 0);
	ck_assert_int_eq(info.rxcounter, 0);
	ck_assert_int_eq(info.txcounter, 0);
	ck_assert_int_eq(info.rxtotal, 42);
	ck_assert_int_eq(info.txtotal, 24);
	ck_assert_int_eq((uint64_t)info.created, c);
	ck_assert_int_eq((uint64_t)info.updated, 123456);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getiflist_lists_interfaces)
{
	int ret;
	iflist *dbifl = NULL, *dbifl_i = NULL;

	cfg.interfaceorder = 0;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("a");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("b");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_getiflist(&dbifl);
	ck_assert_int_eq(ret, 4);

	dbifl_i = dbifl;

	ret = db_close();
	ck_assert_int_eq(ret, 1);

	ck_assert_str_eq(dbifl_i->interface, "a");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "b");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth0");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth1");
	ck_assert_ptr_eq(dbifl_i->next, NULL);

	iflistfree(&dbifl);
	ck_assert_ptr_eq(dbifl, NULL);
}
END_TEST

START_TEST(db_getiflist_orders_interfaces)
{
	int ret;
	iflist *dbifl = NULL, *dbifl_i = NULL;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("a");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("b");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("a", "03. a");
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("b", "01. b");
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth0", "02. eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth1", "04. eth1");
	ck_assert_int_eq(ret, 1);

	/* alphabetical by interface */
	cfg.interfaceorder = 0;

	ret = db_getiflist(&dbifl);
	ck_assert_int_eq(ret, 4);

	dbifl_i = dbifl;

	ck_assert_str_eq(dbifl_i->interface, "a");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "b");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth0");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth1");
	ck_assert_ptr_eq(dbifl_i->next, NULL);

	iflistfree(&dbifl);
	ck_assert_ptr_eq(dbifl, NULL);

	/* alphabetical by alias */
	cfg.interfaceorder = 1;

	ret = db_getiflist(&dbifl);
	ck_assert_int_eq(ret, 4);

	dbifl_i = dbifl;

	ret = db_close();
	ck_assert_int_eq(ret, 1);

	ck_assert_str_eq(dbifl_i->interface, "b");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth0");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "a");
	ck_assert_ptr_ne(dbifl_i->next, NULL);
	dbifl_i = dbifl_i->next;

	ck_assert_str_eq(dbifl_i->interface, "eth1");
	ck_assert_ptr_eq(dbifl_i->next, NULL);

	iflistfree(&dbifl);
	ck_assert_ptr_eq(dbifl, NULL);
}
END_TEST

START_TEST(db_maintenance_does_not_fault)
{
	int ret;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_vacuum();
	ck_assert_int_eq(ret, 1);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_data_can_be_inserted)
{
	int ret;
	interfaceinfo info;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("foo", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 0);

	ret = db_insertdata("hour", "eth1", 1, 2, 3);
	ck_assert_int_eq(ret, 0);

	ret = db_insertdata("hour", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("day", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("month", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("year", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("top", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	/* verify that totals don't get changed */
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.active, 1);
	ck_assert_int_eq(info.rxcounter, 0);
	ck_assert_int_eq(info.txcounter, 0);
	ck_assert_int_eq(info.rxtotal, 0);
	ck_assert_int_eq(info.txtotal, 0);
	ck_assert_int_ne(info.created, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_data_can_be_retrieved)
{
	int ret;
	dbdatalist *datalist = NULL, *datalist_iterator = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("hour", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("hour", "eth0", 10, 20, 10000);
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(datainfo.count, 2);
	ck_assert_int_eq(datainfo.minrx, 1);
	ck_assert_int_eq(datainfo.maxrx, 10);
	ck_assert_int_eq(datainfo.sumrx, 11);
	ck_assert_int_eq(datainfo.mintx, 2);
	ck_assert_int_eq(datainfo.maxtx, 20);
	ck_assert_int_eq(datainfo.sumtx, 22);
	/* db_insertdata rounds the timestamps to full hours */
	ck_assert_int_eq((int)datainfo.maxtime, 7200);
	ck_assert_int_eq((int)datainfo.mintime, 0);

	datalist_iterator = datalist;

	ck_assert_int_eq(datalist_iterator->rx, 1);
	ck_assert_int_eq(datalist_iterator->tx, 2);
	ck_assert_int_eq(datalist_iterator->timestamp, 0);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 10);
	ck_assert_int_eq(datalist_iterator->tx, 20);
	ck_assert_int_eq(datalist_iterator->timestamp, 7200);

	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_data_can_be_inserted_utc)
{
	int ret;
	interfaceinfo info;

	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("foo", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 0);

	ret = db_insertdata("hour", "eth1", 1, 2, 3);
	ck_assert_int_eq(ret, 0);

	ret = db_insertdata("hour", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("day", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("month", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("year", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("top", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	/* verify that totals don't get changed */
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.active, 1);
	ck_assert_int_eq(info.rxcounter, 0);
	ck_assert_int_eq(info.txcounter, 0);
	ck_assert_int_eq(info.rxtotal, 0);
	ck_assert_int_eq(info.txtotal, 0);
	ck_assert_int_ne(info.created, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_data_can_be_retrieved_utc)
{
	int ret;
	dbdatalist *datalist = NULL, *datalist_iterator = NULL;
	dbdatalistinfo datainfo;

	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("hour", "eth0", 1, 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_insertdata("hour", "eth0", 10, 20, 10000);
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(datainfo.count, 2);
	ck_assert_int_eq(datainfo.minrx, 1);
	ck_assert_int_eq(datainfo.maxrx, 10);
	ck_assert_int_eq(datainfo.sumrx, 11);
	ck_assert_int_eq(datainfo.mintx, 2);
	ck_assert_int_eq(datainfo.maxtx, 20);
	ck_assert_int_eq(datainfo.sumtx, 22);
	/* db_insertdata rounds the timestamps to full hours */
	ck_assert_int_eq((int)datainfo.maxtime, 7200);
	ck_assert_int_eq((int)datainfo.mintime, 0);

	datalist_iterator = datalist;

	ck_assert_int_eq(datalist_iterator->rx, 1);
	ck_assert_int_eq(datalist_iterator->tx, 2);
	ck_assert_int_eq(datalist_iterator->timestamp, 0);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 10);
	ck_assert_int_eq(datalist_iterator->tx, 20);
	ck_assert_int_eq(datalist_iterator->timestamp, 7200);

	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_fatal_errors_get_detected)
{
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_OK), 0);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_FULL), 0);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_IOERR), 0);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_LOCKED), 0);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_BUSY), 0);

	ck_assert_int_eq(db_iserrcodefatal(SQLITE_ERROR), 1);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_ABORT), 1);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_EMPTY), 1);
	ck_assert_int_eq(db_iserrcodefatal(SQLITE_READONLY), 1);
}
END_TEST

START_TEST(db_validate_with_valid_version)
{
	int ret;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_validate(0);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_validate(1);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_validate_with_no_version)
{
	int ret;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_exec("delete from info where name='dbversion';");
	ck_assert_int_eq(ret, 1);

	ret = db_validate(0);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_validate(1);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_validate_with_low_version)
{
	int ret;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_exec("update info set value='-1' where name='dbversion';");
	ck_assert_int_eq(ret, 1);

	ret = db_validate(0);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_validate(1);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_validate_with_high_version)
{
	int ret;
	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_exec("update info set value='100' where name='dbversion';");
	ck_assert_int_eq(ret, 1);

	ret = db_validate(0);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_validate(1);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(db_errcode, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_returns_data_in_order_regardless_of_input_order)
{
	int ret;
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethorder");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethorder", 5, 6, get_timestamp(2015, 3, 5, 15, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ethorder", 3, 4, get_timestamp(2012, 6, 10, 15, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ethorder", 7, 8, get_timestamp(2017, 2, 4, 15, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ethorder", 1, 2, get_timestamp(1995, 7, 20, 15, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "ethorder", "day", 10);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	datalist_i = datalist;

	ck_assert_int_lt(datalist->timestamp, datalist->next->timestamp);
	ck_assert_int_lt(datalist->next->timestamp, datalist->next->next->timestamp);
	ck_assert_int_lt(datalist->next->next->timestamp, datalist->next->next->next->timestamp);

	ck_assert_int_eq(datalist_i->rx, 1);
	ck_assert_int_eq(datalist_i->tx, 2);
	datalist_i = datalist_i->next;
	ck_assert_int_eq(datalist_i->rx, 3);
	ck_assert_int_eq(datalist_i->tx, 4);
	datalist_i = datalist_i->next;
	ck_assert_int_eq(datalist_i->rx, 5);
	ck_assert_int_eq(datalist_i->tx, 6);
	datalist_i = datalist_i->next;
	ck_assert_int_eq(datalist_i->rx, 7);
	ck_assert_int_eq(datalist_i->tx, 8);

	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

void range_test_month_setup(void)
{
	int ret, i;
	cfg.monthrotate = 2; /* this should have no effect */

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 6; i++) {
		ret = db_insertdata("month", "ethtest", 1, 2, get_timestamp(2000, i, 1, 0, 0));
		ck_assert_int_eq(ret, 1);
	}
}

START_TEST(db_getdata_range_can_get_months_without_range_defined)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				break;
			case 5:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-06-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_matching_existing_data)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "2000-01-01", "2000-06-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				break;
			case 5:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-06-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_past_existing_data)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "1999-01-01", "2000-08-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				break;
			case 5:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-06-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_limiting_begin_and_end)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "2000-02-01", "2000-04-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 3);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				break;
			case 2:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-04-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_limiting_begin)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "2000-03-01", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-03-01");
				break;
			case 3:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-06-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_limiting_begin_with_limit)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 3, "2000-03-01", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 3);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-03-01");
				break;
			case 2:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-05-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_limiting_end)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "2000-04-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				break;
			case 3:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-04-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_limiting_end_with_limit)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 3, "", "2000-04-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 3);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				break;
			case 2:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-04-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_on_same_month)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "2000-04-01", "2000-04-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-04-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_months_with_range_past_first_day_of_month)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_month_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 3, "2000-02-02", "2000-05-06");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 3);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-03-01");
				break;
			case 2:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-05-01");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

void range_test_hour_setup(void)
{
	int ret, i, j;
	cfg.monthrotate = 2; /* this should have no effect */

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (j = 2; j < 5; j++) {
		for (i = 0; i < 24; i++) {
			ret = db_insertdata("hour", "ethtest", 1, 2, get_timestamp(2002, 2, j, i, 0));
			ck_assert_int_eq(ret, 1);
		}
	}
}

START_TEST(db_getdata_range_can_get_hours_without_range_defined)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 72);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 00:00");
				break;
			case 71:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-04 23:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_matching_existing_data)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-02-02 00:00", "2002-02-04 23:00");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 72);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 00:00");
				break;
			case 71:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-04 23:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_past_existing_data)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-01-01 15:00", "2002-02-04 23:30");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 72);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 00:00");
				break;
			case 71:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-04 23:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_limiting_begin_and_end)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-02-02 20:00", "2002-02-03 17:00");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 22);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			case 21:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-03 17:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_limiting_begin)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-02-02 20:00", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 52);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			case 51:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-04 23:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_limiting_begin_with_limit)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 11, "2002-02-02 20:00", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 11);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			case 10:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-03 06:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_limiting_end)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "", "2002-02-02 20:00");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 21);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 00:00");
				break;
			case 20:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_limiting_end_with_limit)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 5, "", "2002-02-02 20:00");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 5);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 16:00");
				break;
			case 4:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_can_get_hours_with_range_on_same_hour)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	range_test_hour_setup();

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-02-02 20:00", "2002-02-02 20:00");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d %H:%M", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2002-02-02 20:00");
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "hour", 0, "2002-02-02 20:15", "2002-02-02 20:45");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_percentile_groups_half_hour_timezone_hours)
{
	int ret;
	uint64_t hourstart;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	setenv("TZ", "Asia/Kolkata", 1);
	tzset();

	hourstart = get_timestamp(2026, 1, 15, 10, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic_dated("ethtest", 1, 10, get_timestamp(2026, 1, 15, 10, 0)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 2, 20, get_timestamp(2026, 1, 15, 10, 5)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 4, 40, get_timestamp(2026, 1, 15, 10, 30)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 8, 80, get_timestamp(2026, 1, 15, 10, 55)), 1);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "percentile", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_ptr_ne(datalist, NULL);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstart);
	ck_assert_int_eq(datalist->rx, 15);
	ck_assert_int_eq(datalist->tx, 150);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "percentile", 744, "2026-01-15", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_ptr_ne(datalist, NULL);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstart);
	ck_assert_int_eq(datalist->rx, 15);
	ck_assert_int_eq(datalist->tx, 150);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_percentile_aligns_group_timestamps_to_hour)
{
	int ret;
	uint64_t hourstart;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	hourstart = get_timestamp(2026, 1, 15, 0, 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	/* first stored slot of the hour is :05, as when an interface is added mid-hour */
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 7, 9, get_timestamp(2026, 1, 15, 0, 5)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 3, 1, get_timestamp(2026, 1, 15, 0, 10)), 1);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "percentile", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_ptr_ne(datalist, NULL);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstart);
	ck_assert_int_eq(datalist->rx, 10);
	ck_assert_int_eq(datalist->tx, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "percentile", 744, "2026-01-15", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_ptr_ne(datalist, NULL);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstart);
	ck_assert_int_eq(datalist->rx, 10);
	ck_assert_int_eq(datalist->tx, 10);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_with_merged_interfaces)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethother");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
		ret = db_addtraffic_dated("ethother", 3, 7, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtest+ethother", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				ck_assert_int_eq(datalist_i->rx, 80);
				ck_assert_int_eq(datalist_i->tx, 180);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getdata_range_with_long_merged_interfaces)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtester");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethotherthing");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethreallyfast");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethturtle");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtester", 1, 2, get_timestamp(2010, 9, i, 0, 0));
		ck_assert_int_eq(ret, 1);
		ret = db_addtraffic_dated("ethotherthing", 3, 7, get_timestamp(2010, 9, i, 0, 0));
		ck_assert_int_eq(ret, 1);
		ret = db_addtraffic_dated("ethreallyfast", 4, 8, get_timestamp(2010, 9, i, 0, 0));
		ck_assert_int_eq(ret, 1);
		ret = db_addtraffic_dated("ethturtle", 5, 9, get_timestamp(2010, 9, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtester+ethotherthing+ethreallyfast+ethturtle", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2010-09-01");
				ck_assert_int_eq(datalist_i->rx, 260);
				ck_assert_int_eq(datalist_i->tx, 520);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "ethotherthing+ethreallyfast+ethturtle", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2010-09-01");
				ck_assert_int_eq(datalist_i->rx, 240);
				ck_assert_int_eq(datalist_i->tx, 480);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_without_monthrotate)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				ck_assert_int_eq(datalist_i->rx, 20);
				ck_assert_int_eq(datalist_i->tx, 40);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_with_monthrotate)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 7;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 2);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				ck_assert_int_eq(datalist_i->rx, 6);
				ck_assert_int_eq(datalist_i->tx, 12);
				break;
			case 1:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				ck_assert_int_eq(datalist_i->rx, 14);
				ck_assert_int_eq(datalist_i->tx, 28);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_with_monthrotate_when_dst_changes)
{
	int ret, i;
	char timestamp[64];
	const char *expected[] = {"2026-02-01", "2026-03-01", "2026-10-01", "2026-11-01"};
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 15;

	/* DST begins on 2026-03-08 and ends on 2026-11-01 at 02:00 */
	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2026, 3, 14, 23, 30)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2026, 3, 15, 0, 30)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2026, 11, 14, 23, 30)), 1);
	ck_assert_int_eq(db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2026, 11, 15, 0, 30)), 1);

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	datalist_i = datalist;
	for (i = 0; i < 4; i++) {
		strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
		ck_assert_str_eq(timestamp, expected[i]);
		ck_assert_int_eq(datalist_i->rx, 1);
		ck_assert_int_eq(datalist_i->tx, 2);
		datalist_i = datalist_i->next;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_without_monthrotate_utc)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;
	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				ck_assert_int_eq(datalist_i->rx, 20);
				ck_assert_int_eq(datalist_i->tx, 40);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_addtraffic_with_monthrotate_utc)
{
	int ret, i;
	char timestamp[64];
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 7;
	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	for (i = 1; i <= 20; i++) {
		ret = db_addtraffic_dated("ethtest", 1, 2, get_timestamp(2000, 2, i, 0, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "ethtest", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 2);
	datalist_i = datalist;
	i = 0;
	while (datalist_i != NULL) {
		switch (i) {
			case 0:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-01-01");
				ck_assert_int_eq(datalist_i->rx, 6);
				ck_assert_int_eq(datalist_i->tx, 12);
				break;
			case 1:
				strftime(timestamp, 64, "%Y-%m-%d", localtime(&datalist_i->timestamp));
				ck_assert_str_eq(timestamp, "2000-02-01");
				ck_assert_int_eq(datalist_i->rx, 14);
				ck_assert_int_eq(datalist_i->tx, 28);
				break;
			default:
				break;
		}
		datalist_i = datalist_i->next;
		i++;
	}
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_timestamps_roundtrip_with_utc_on_non_utc_host)
{
	int ret;
	uint64_t stamp, hourstamp;
	interfaceinfo info;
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
	ret = db_setcreation("eth0", (time_t)stamp);
	ck_assert_int_eq(ret, 1);
	ret = db_setupdated("eth0", (time_t)stamp);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 10, 20, stamp);
	ck_assert_int_eq(ret, 1);

	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.created, (time_t)stamp);
	ck_assert_int_eq(info.updated, (time_t)stamp);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datalist->timestamp, (time_t)hourstamp);
	ck_assert_int_eq(datalist->rx, 10);
	ck_assert_int_eq(datalist->tx, 20);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_insertdata_hour_stores_utc_hour)
{
	int ret;
	uint64_t stamp;
	sqlite3_stmt *sqlstmt = NULL;
	const unsigned char *date;

	setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
	tzset();

	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	stamp = get_timestamp(2024, 6, 15, 1, 30);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_insertdata("hour", "eth0", 1, 2, stamp);
	ck_assert_int_eq(ret, 1);

	ret = sqlite3_prepare_v2(db, "select date from hour", -1, &sqlstmt, NULL);
	ck_assert_int_eq(ret, SQLITE_OK);
	ck_assert_int_eq(sqlite3_step(sqlstmt), SQLITE_ROW);
	date = sqlite3_column_text(sqlstmt, 0);
	ck_assert_ptr_ne(date, NULL);
	ck_assert_str_eq((const char *)date, "2024-06-15 01:00:00");
	sqlite3_finalize(sqlstmt);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_get_date_generator_can_generate_dates)
{

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo, 'localtime')"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo, 'localtime')"), NULL);
}
END_TEST

START_TEST(db_get_date_generator_can_generate_dates_with_monthrotate)
{

	cfg.monthrotate = 10;
	cfg.monthrotateyears = 0;

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo, 'localtime', '-9 days')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo, 'localtime')"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo, 'localtime')"), NULL);

	cfg.monthrotate = 8;
	cfg.monthrotateyears = 1;

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo, 'localtime', '-7 days')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo, 'localtime', '-7 days')"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo, 'localtime')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo, 'localtime')"), NULL);
}
END_TEST

START_TEST(db_get_date_generator_can_generate_dates_utc)
{
	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo)"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo)"), NULL);
}
END_TEST

START_TEST(db_get_date_generator_can_generate_dates_with_monthrotate_utc)
{
	cfg.useutc = 1;
	validatecfg(CT_Daemon);

	cfg.monthrotate = 10;
	cfg.monthrotateyears = 0;

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo, '-9 days')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo)"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo)"), NULL);

	cfg.monthrotate = 8;
	cfg.monthrotateyears = 1;

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 0, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 0, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 0, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 0, "foo"), "strftime('%Y-%m-01', foo, '-7 days')"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 0, "foo"), "strftime('%Y-01-01', foo, '-7 days')"), NULL);

	ck_assert_ptr_ne(strstr(db_get_date_generator(0, 1, "foo"), "minutes"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(1, 1, "foo"), "strftime('%Y-%m-%d %H:00:00', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(2, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(5, 1, "foo"), "date(foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(3, 1, "foo"), "strftime('%Y-%m-01', foo)"), NULL);
	ck_assert_ptr_ne(strstr(db_get_date_generator(4, 1, "foo"), "strftime('%Y-01-01', foo)"), NULL);
}
END_TEST

START_TEST(getifaceinquery_does_not_mess_regular_interfaces)
{
	char *result;

	result = getifaceinquery("eth0");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth0'");
	free(result);

	/* this isn't a realistic scenario but doesn't hurt to have a test */
	result = getifaceinquery("eth0 with space");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth0 with space'");
	free(result);

	result = getifaceinquery("em1_em2");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'em1_em2'");
	free(result);

	result = getifaceinquery("em1-em2");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'em1-em2'");
	free(result);
}
END_TEST

START_TEST(getifaceinquery_can_create_merge_queries)
{
	char *result;

	result = getifaceinquery("eth0+eth1");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth0','eth1'");
	free(result);

	result = getifaceinquery("eth1+eth0");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth1','eth0'");
	free(result);

	result = getifaceinquery("eth0+em1+eth1");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth0','em1','eth1'");
	free(result);
}
END_TEST

START_TEST(getifaceinquery_can_create_merge_query_longer_than_single_interface_maxlen)
{
	char *result;

	result = getifaceinquery("eth0+em1+eth1+eth2+em2+eth3+eth4+em3+eth5");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "'eth0','em1','eth1','eth2','em2','eth3','eth4','em3','eth5'");
	free(result);
}
END_TEST

START_TEST(getifaceinquery_does_not_tolerate_nonsense)
{
	char *result;

	result = getifaceinquery("");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("+eth0");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth0+");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("+eth0+");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth0++eth1");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth0+++eth1");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth0+eth1++eth2");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("+++ATH0");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth*");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth%");
	ck_assert_ptr_eq(result, NULL);

	result = getifaceinquery("eth*+vn*");
	ck_assert_ptr_eq(result, NULL);
}
END_TEST

START_TEST(db_getinterfaceid_can_get_ids)
{
	int ret;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth3");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 3);

	ret = (int)db_getinterfaceid("eth0", 0);
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfaceid("eth0", 1);
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfaceid("eth1", 0);
	ck_assert_int_eq(ret, 2);

	ret = (int)db_getinterfaceid("eth2", 0);
	ck_assert_int_eq(ret, 0);

	ret = (int)db_getinterfaceid("eth3", 0);
	ck_assert_int_eq(ret, 3);

	ret = (int)db_getinterfaceid("eth2", 1);
	ck_assert_int_eq(ret, 4);

	ret = (int)db_getinterfaceid("eth2", 0);
	ck_assert_int_eq(ret, 4);

	ret = (int)db_getinterfacecount();
	ck_assert_int_eq(ret, 4);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceidin_can_get_in_groups)
{
	int ret;
	char *result;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth3");
	ck_assert_int_eq(ret, 1);

	result = db_getinterfaceidin("eth0");
	ck_assert_str_eq(result, "1");
	free(result);

	result = db_getinterfaceidin("eth0+eth1");
	ck_assert_str_eq(result, "1,2");
	free(result);

	result = db_getinterfaceidin("eth0+eth3");
	ck_assert_str_eq(result, "1,3");
	free(result);

	result = db_getinterfaceidin("eth0+eth3+eth1");
	ck_assert_str_eq(result, "1,2,3");
	free(result);

	result = db_getinterfaceidin("eth0+eth3+eth1+eth4");
	ck_assert_ptr_eq(result, NULL);
	ck_assert_int_eq((int)db_getinterfacecountbyname("eth0+eth3+eth1+eth4"), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceidin_can_handle_error_situations)
{
	int ret;
	char *result;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	result = db_getinterfaceidin("+eth0");
	ck_assert_ptr_eq(result, NULL);

	result = db_getinterfaceidin("eth4");
	ck_assert_ptr_eq(result, NULL);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceidin_can_handle_long_merge_within_parameter_limit)
{
	int i, ret, pos;
	char name[16], merge[MAXIFPARAMLEN], expected[64];
	char *result;
	interfaceinfo info;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	pos = 0;
	for (i = 0; i < 19; i++) {
		snprintf(name, sizeof(name), "vlan%04d", i);
		ck_assert_int_eq((int)strlen(name), 8);
		ret = db_addtraffic(name, 1, 1);
		ck_assert_int_eq(ret, 1);
		if (i > 0) {
			merge[pos++] = '+';
		}
		memcpy(merge + pos, name, 8);
		pos += 8;
	}
	merge[pos] = '\0';
	ck_assert_int_lt(pos, MAXIFPARAMLEN);

	ret = (int)db_getinterfacecountbyname(merge);
	ck_assert_int_eq(ret, 19);

	pos = 0;
	for (i = 1; i <= 19; i++) {
		if (i > 1) {
			expected[pos++] = ',';
		}
		pos += snprintf(expected + pos, sizeof(expected) - (size_t)pos, "%d", i);
	}
	result = db_getinterfaceidin(merge);
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, expected);
	free(result);

	ret = db_getinterfaceinfo(merge, &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 19);
	ck_assert_int_eq(info.txtotal, 19);
	ck_assert_str_eq(info.name, merge);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfacecountbyname_can_handle_max_length_merge)
{
	int ret, i, count, commas;
	unsigned int c;
	char name[2], merge[MAXIFPARAMLEN];
	char *result;
	size_t pos;
	interfaceinfo info;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_exec("insert into interface (id, name, active, created, updated, rxcounter, txcounter, rxtotal, txtotal) values (999, 'pad', 1, '2000-01-01', '2000-01-01', 0, 0, 0, 0)");
	ck_assert_int_eq(ret, 1);

	pos = 0;
	count = 0;
	for (c = 32; count < 128 && c < 255; c++) {
		if (c == '+' || c == '\'' || c == '"' || c == '<' || c == '>' || c == ';' || c == '\\' || c == '*' || c == '%' || c == 127) {
			continue;
		}
		name[0] = (char)c;
		name[1] = '\0';
		ret = db_addtraffic_dated(name, 1, 1, get_timestamp(2000, 2, 1, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (count > 0) {
			merge[pos++] = '+';
		}
		merge[pos++] = (char)c;
		count++;
	}
	merge[pos] = '\0';
	ck_assert_int_eq(count, 128);
	ck_assert_int_eq(pos, MAXIFPARAMLEN - 1);

	ret = (int)db_getinterfacecountbyname(merge);
	ck_assert_int_eq(ret, 128);

	result = db_getinterfaceidin(merge);
	ck_assert_ptr_ne(result, NULL);
	ck_assert_int_eq(strncmp(result, "1000,", 5), 0);
	commas = 0;
	for (i = 0; result[i] != '\0'; i++) {
		if (result[i] == ',') {
			commas++;
		}
	}
	ck_assert_int_eq(commas, 127);
	free(result);

	ret = db_getinterfaceinfo(merge, &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, merge);
	ck_assert_int_eq(info.rxtotal, 128);
	ck_assert_int_eq(info.txtotal, 128);

	ret = db_getdata_range(&datalist, &datainfo, merge, "top", 10, "1990-01-01", "2100-01-01");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datainfo.sumrx, 128);
	ck_assert_int_eq(datainfo.sumtx, 128);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceinfo_can_handle_interface_merges)
{
	int ret;
	interfaceinfo info;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth0", 1, 1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth1", 2, 2);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth2", 5, 5);
	ck_assert_int_eq(ret, 1);

	ret = db_getinterfaceinfo("eth0+ethnone", &info);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq((int)db_getinterfacecountbyname("eth0+ethnone"), 0);

	ret = db_getinterfaceinfo("eth0+eth1", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 3);
	ck_assert_int_eq(info.txtotal, 3);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth0+eth1");

	ret = db_getinterfaceinfo("eth1+eth2", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 7);
	ck_assert_int_eq(info.txtotal, 7);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth1+eth2");

	ret = db_getinterfaceinfo("eth0+eth1+eth2", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 8);
	ck_assert_int_eq(info.txtotal, 8);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth0+eth1+eth2");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceinfo_can_handle_interface_merges_with_long_name)
{
	int ret;
	interfaceinfo info;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth0notsolong", 1, 1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth1withratherlongname", 2, 2);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth2withstillmuchlongername", 5, 5);
	ck_assert_int_eq(ret, 1);

	ret = db_getinterfaceinfo("eth0notsolong+ethnone", &info);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq((int)db_getinterfacecountbyname("eth0notsolong+ethnone"), 0);

	ret = db_getinterfaceinfo("eth0notsolong+eth1withratherlongname", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 3);
	ck_assert_int_eq(info.txtotal, 3);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth0notsolong+eth1withratherlongname");

	ret = db_getinterfaceinfo("eth1withratherlongname+eth2withstillmuchlongername", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 7);
	ck_assert_int_eq(info.txtotal, 7);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth1withratherlongname+eth2withstillmuchlongername");

	ret = db_getinterfaceinfo("eth0notsolong+eth1withratherlongname+eth2withstillmuchlongername", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 8);
	ck_assert_int_eq(info.txtotal, 8);
	ck_assert_int_gt(info.updated, 1000);
	ck_assert_int_lt(info.updated, 2100000000);
	ck_assert_str_eq(info.name, "eth0notsolong+eth1withratherlongname+eth2withstillmuchlongername");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceinfo_can_handle_invalid_input)
{
	int ret;
	interfaceinfo info;


	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth0", 1, 1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth1", 2, 2);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic("eth2", 5, 5);
	ck_assert_int_eq(ret, 1);

	ret = db_getinterfaceinfo("eth0+", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_getinterfaceinfo("+", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_getinterfaceinfo("++", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_getinterfaceinfo("", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_getinterfaceinfo("ethunknown", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfaceinfo_returns_error_when_query_step_fails)
{
	int ret;
	interfaceinfo info;

	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic("eth0", 100, 200);
	ck_assert_int_eq(ret, 1);

	ret = db_exec("PRAGMA foreign_keys = OFF");
	ck_assert_int_eq(ret, 1);
	ret = db_exec("ALTER TABLE interface RENAME TO interface_real");
	ck_assert_int_eq(ret, 1);
	ret = db_exec("CREATE VIEW interface AS SELECT id, name, alias, active, created, updated, rxcounter, txcounter, abs(-9223372036854775808) AS rxtotal, txtotal FROM interface_real");
	ck_assert_int_eq(ret, 1);

	memset(&info, 0, sizeof(info));
	db_errcode = 0;
	ret = db_getinterfaceinfo("eth0", &info);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_ne(db_errcode, 0);
	ck_assert_int_eq(info.rxtotal, 0);
	ck_assert_int_eq(info.txtotal, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_getinterfacecountbyname_returns_error_when_query_step_fails)
{
	int ret;
	uint64_t count;

	suppress_output();

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_exec("PRAGMA foreign_keys = OFF");
	ck_assert_int_eq(ret, 1);
	ret = db_exec("ALTER TABLE interface RENAME TO interface_real");
	ck_assert_int_eq(ret, 1);
	/* SQLite before 3.7.11 can ignore abs(INT64_MIN) overflow in a WHERE clause */
	ret = db_exec("CREATE VIEW interface AS SELECT id, name, alias, active, created, updated, rxcounter, txcounter, rxtotal, txtotal FROM interface_real WHERE (SELECT abs(-9223372036854775808))");
	ck_assert_int_eq(ret, 1);

	db_errcode = 0;
	count = db_getinterfacecountbyname("eth0");
	ck_assert_int_eq(count, 0);
	ck_assert_int_ne(db_errcode, 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_interface_merge_can_use_suffix_wildcards)
{
	int ret;
	char *result;
	interfaceinfo info;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;
	cfg.interfaceorder = 0;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("eth", 1, 1, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth0", 2, 2, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth1", 4, 4, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("vn0", 8, 8, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("vn1", 16, 16, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("lo", 32, 32, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("Eth0", 64, 64, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ethernet", 128, 128, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth_0", 256, 256, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ethX0", 512, 512, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("wlan0", 1024, 1024, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecountbyname("eth*");
	ck_assert_int_eq(ret, 6);
	ret = (int)db_getinterfacecountbyname("eth%");
	ck_assert_int_eq(ret, 6);
	ret = (int)db_getinterfacecountbyname("vn*");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("eth*+vn*");
	ck_assert_int_eq(ret, 8);
	ret = (int)db_getinterfacecountbyname("lo+eth%");
	ck_assert_int_eq(ret, 7);
	ret = (int)db_getinterfacecountbyname("Eth*");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("eth_*");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("th*");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("zzz%");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*+eth0");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*+ethernet*");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*+zzz*");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("*eth");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*0");
	ck_assert_int_eq(ret, 0);

	result = db_getinterfaceidin("eth*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,3,10,9,8");
	free(result);

	result = db_getinterfaceidin("eth%");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,3,10,9,8");
	free(result);

	result = db_getinterfaceidin("eth*+vn%");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,3,10,9,8,4,5");
	free(result);

	result = db_getinterfaceidin("lo+vn*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "6,4,5");
	free(result);

	result = db_getinterfaceidin("eth_*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "9");
	free(result);

	result = db_getinterfaceidin("eth*+eth0");
	ck_assert_ptr_eq(result, NULL);

	ret = db_getinterfaceinfo("eth*", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, "eth*");
	ck_assert_int_eq(info.rxtotal, 903);
	ck_assert_int_eq(info.txtotal, 903);

	ret = db_getinterfaceinfo("eth*+vn%", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, "eth*+vn%");
	ck_assert_int_eq(info.rxtotal, 927);
	ck_assert_int_eq(info.txtotal, 927);

	ret = db_getinterfaceinfo("Eth*", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, "Eth*");
	ck_assert_int_eq(info.rxtotal, 64);

	ret = db_getinterfaceinfo("zzz*", &info);
	ck_assert_int_eq(ret, 0);

	ret = db_getdata_range(&datalist, &datainfo, "eth*+vn*", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datainfo.sumrx, 927);
	ck_assert_int_eq(datainfo.sumtx, 927);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth_*", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datainfo.sumrx, 256);
	ck_assert_int_eq(datainfo.sumtx, 256);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_interface_merge_can_use_aliases)
{
	int ret;
	char *result;
	interfaceinfo info;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.monthrotate = 1;
	cfg.interfaceorder = 0;
	cfg.ifacematchmethod = 3;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("eth0", 1, 1, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth0", "LAN");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth1", 2, 2, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth1", "Internet");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("wlan0", 4, 4, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("wlan0", "lan-guest");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("lo", 8, 8, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("lo", "ETH-loop");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("eth2", 16, 16, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("eth2", "ethernet");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("wan0", 32, 32, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("wan0", "internal");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("tap0", 64, 64, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("tap0", "net");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("tap1", 7, 7, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("tap1", "net");
	ck_assert_int_eq(ret, 1);
	ret = db_addtraffic_dated("ppp0", 128, 128, get_timestamp(2000, 2, 1, 0, 0));
	ck_assert_int_eq(ret, 1);
	ret = db_setalias("ppp0", "other");
	ck_assert_int_eq(ret, 1);

	ret = (int)db_getinterfacecountbyname("LAN+Internet");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("eth0+Internet");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("lan+internet");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("wan0+LAN");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("n+other");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("net+tap1");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("net+tap0");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("missing+LAN");
	ck_assert_int_eq(ret, 0);

	result = db_getinterfaceidin("LAN+Internet");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2");
	free(result);

	result = db_getinterfaceidin("eth0+Internet");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2");
	free(result);

	result = db_getinterfaceidin("wan0+LAN");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "6,1");
	free(result);

	result = db_getinterfaceidin("n+other");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "7,9");
	free(result);

	result = db_getinterfaceidin("net+tap1");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "8,7");
	free(result);

	ret = db_getinterfaceinfo("LAN+Internet", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, "LAN+Internet");
	ck_assert_int_eq(info.rxtotal, 3);
	ck_assert_int_eq(info.txtotal, 3);

	ret = db_getinterfaceinfo("n+other", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 192);
	ck_assert_int_eq(info.txtotal, 192);

	ret = db_getinterfaceinfo("net+tap1", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 71);

	ret = db_getdata_range(&datalist, &datainfo, "LAN+Internet", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 1);
	ck_assert_int_eq(datainfo.sumrx, 3);
	ck_assert_int_eq(datainfo.sumtx, 3);
	dbdatalistfree(&datalist);

	ret = (int)db_getinterfacecountbyname("LAN*");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("LAN%");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("n*");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("eth*");
	ck_assert_int_eq(ret, 4);
	ret = (int)db_getinterfacecountbyname("eth%");
	ck_assert_int_eq(ret, 4);
	ret = (int)db_getinterfacecountbyname("inter*");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("eth*+ethernet");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("lan*+LAN");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*+internal");
	ck_assert_int_eq(ret, 5);

	result = db_getinterfaceidin("LAN*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,3");
	free(result);

	result = db_getinterfaceidin("LAN%");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,3");
	free(result);

	result = db_getinterfaceidin("n*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "7,8");
	free(result);

	result = db_getinterfaceidin("eth*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,5,4");
	free(result);

	result = db_getinterfaceidin("inter*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "2,6");
	free(result);

	result = db_getinterfaceidin("eth*+ethernet");
	ck_assert_ptr_eq(result, NULL);

	result = db_getinterfaceidin("eth*+internal");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,5,4,6");
	free(result);

	ret = db_getinterfaceinfo("n*", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_str_eq(info.name, "n*");
	ck_assert_int_eq(info.rxtotal, 71);

	ret = db_getinterfaceinfo("eth*", &info);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(info.rxtotal, 27);

	cfg.ifacematchmethod = 2;
	ret = (int)db_getinterfacecountbyname("lan+internet");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("n+other");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*");
	ck_assert_int_eq(ret, 4);

	cfg.ifacematchmethod = 1;
	ret = (int)db_getinterfacecountbyname("LAN+Internet");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("lan+internet");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("LAN*");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("lan*");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("lan%");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("inter*");
	ck_assert_int_eq(ret, 1);
	ret = (int)db_getinterfacecountbyname("eth*");
	ck_assert_int_eq(ret, 3);
	ret = (int)db_getinterfacecountbyname("eth*+internal");
	ck_assert_int_eq(ret, 4);

	result = db_getinterfaceidin("LAN*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1");
	free(result);

	result = db_getinterfaceidin("lan*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "3");
	free(result);

	result = db_getinterfaceidin("inter*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "6");
	free(result);

	result = db_getinterfaceidin("eth*");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,5");
	free(result);

	result = db_getinterfaceidin("eth*+internal");
	ck_assert_ptr_ne(result, NULL);
	ck_assert_str_eq(result, "1,2,5,6");
	free(result);

	cfg.ifacematchmethod = 0;
	ret = (int)db_getinterfacecountbyname("LAN+Internet");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth0+eth1");
	ck_assert_int_eq(ret, 2);
	ret = (int)db_getinterfacecountbyname("LAN*");
	ck_assert_int_eq(ret, 0);
	ret = (int)db_getinterfacecountbyname("eth*");
	ck_assert_int_eq(ret, 3);
	ret = (int)db_getinterfacecountbyname("eth0+ethnone");
	ck_assert_int_eq(ret, 0);
	result = db_getinterfaceidin("eth0+ethnone");
	ck_assert_ptr_eq(result, NULL);
	ret = (int)db_getinterfacecountbyname("eth0+eth0");
	ck_assert_int_eq(ret, 0);
	result = db_getinterfaceidin("eth0+eth0");
	ck_assert_ptr_eq(result, NULL);

	cfg.ifacematchmethod = 3;
	ret = (int)db_getinterfacecountbyname("eth0+ethnone");
	ck_assert_int_eq(ret, 0);
	result = db_getinterfaceidin("eth0+ethnone");
	ck_assert_ptr_eq(result, NULL);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(getqueryinterfacecount_can_count)
{
	ck_assert_int_eq(getqueryinterfacecount("eth0"), 1);
	ck_assert_int_eq(getqueryinterfacecount("eth1"), 1);
	ck_assert_int_eq(getqueryinterfacecount("eth1+eth2"), 2);
	ck_assert_int_eq(getqueryinterfacecount("eth1+eth2+eth3"), 3);
	ck_assert_int_eq(getqueryinterfacecount("eth1+eth2+eth3+eth1"), 4);
	ck_assert_int_eq(getqueryinterfacecount("eth0+eth0"), 2);
	ck_assert_int_eq(getqueryinterfacecount("eth0++eth1"), 0);
	ck_assert_int_eq(getqueryinterfacecount(""), 0);
	ck_assert_int_eq(getqueryinterfacecount("1"), 1);
	ck_assert_int_eq(getqueryinterfacecount("+"), 0);
	ck_assert_int_eq(getqueryinterfacecount("++"), 0);
	ck_assert_int_eq(getqueryinterfacecount("+ +"), 0);
	ck_assert_int_eq(getqueryinterfacecount("+ethsomething"), 0);
	ck_assert_int_eq(getqueryinterfacecount("ethnothing+"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth+nothing"), 2);
	ck_assert_int_eq(getqueryinterfacecount("ethlongcanbelong+ethnotsoshort+ethdoesnotcare"), 3);
	ck_assert_int_eq(getqueryinterfacecount("eth1/eth2"), 1);
	ck_assert_int_eq(getqueryinterfacecount("eth1/eth2+eth3/eth4"), 2);
	ck_assert_int_eq(getqueryinterfacecount("eth*"), 1);
	ck_assert_int_eq(getqueryinterfacecount("eth%"), 1);
	ck_assert_int_eq(getqueryinterfacecount("eth*+vn%"), 2);
	ck_assert_int_eq(getqueryinterfacecount("eth*+vn*+lo"), 3);
	ck_assert_int_eq(isifacemergeparam("eth0"), 0);
	ck_assert_int_eq(isifacemergeparam(""), 0);
	ck_assert_int_eq(isifacemergeparam("eth0+eth1"), 1);
	ck_assert_int_eq(isifacemergeparam("eth*"), 1);
	ck_assert_int_eq(isifacemergeparam("eth%"), 1);
}
END_TEST

START_TEST(getqueryinterfacecount_can_reject_query_due_to_some_characters)
{
	ck_assert_int_eq(getqueryinterfacecount("eth0;"), 0);
	ck_assert_int_eq(getqueryinterfacecount("<eth0<"), 0);
	ck_assert_int_eq(getqueryinterfacecount(">eth0>"), 0);
	ck_assert_int_eq(getqueryinterfacecount("<eth0>"), 0);
	ck_assert_int_eq(getqueryinterfacecount("\"eth0\""), 0);
	ck_assert_int_eq(getqueryinterfacecount("\'eth0\'"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth0\'"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth0\""), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth0\"+eth1"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth0\\+eth1"), 0);
	ck_assert_int_eq(getqueryinterfacecount("*"), 0);
	ck_assert_int_eq(getqueryinterfacecount("%"), 0);
	ck_assert_int_eq(getqueryinterfacecount("*eth"), 0);
	ck_assert_int_eq(getqueryinterfacecount("et*h"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth*0"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth**"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth*%"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth*+"), 0);
	ck_assert_int_eq(getqueryinterfacecount("+eth*"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth*++vn*"), 0);
	ck_assert_int_eq(getqueryinterfacecount("eth%0"), 0);
}
END_TEST

START_TEST(top_list_returns_items_in_correct_order)
{
	int ret;
	dbdatalist *datalist = NULL, *datalist_iterator = NULL;
	dbdatalistinfo datainfo;
	uint64_t previous_entry;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("ethtest");
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 0, 0, get_timestamp(2000, 3, 10, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 12, 34, get_timestamp(2000, 3, 11, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 0, 0, get_timestamp(2000, 3, 12, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 0, 0, get_timestamp(2000, 3, 13, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 56, 78, get_timestamp(2000, 3, 14, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 1, 1, get_timestamp(2000, 3, 15, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 1, 1, get_timestamp(2000, 3, 16, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("ethtest", 45, 1, get_timestamp(2000, 3, 17, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "ethtest", "top", 10);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(datainfo.count, 8);
	ck_assert_int_eq(datainfo.maxrx, 56);
	ck_assert_int_eq(datainfo.maxtx, 78);
	ck_assert_int_eq(datainfo.minrx, 0);
	ck_assert_int_eq(datainfo.mintx, 0);

	datalist_iterator = datalist;

	ck_assert_int_eq(datalist_iterator->rx, 56);
	ck_assert_int_eq(datalist_iterator->tx, 78);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 12);
	ck_assert_int_eq(datalist_iterator->tx, 34);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 45);
	ck_assert_int_eq(datalist_iterator->tx, 1);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 1);
	ck_assert_int_eq(datalist_iterator->tx, 1);
	previous_entry = (uint64_t)datalist_iterator->timestamp;

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 1);
	ck_assert_int_eq(datalist_iterator->tx, 1);
	ck_assert_int_lt(previous_entry, (uint64_t)datalist_iterator->timestamp);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 0);
	ck_assert_int_eq(datalist_iterator->tx, 0);
	previous_entry = (uint64_t)datalist_iterator->timestamp;

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 0);
	ck_assert_int_eq(datalist_iterator->tx, 0);
	ck_assert_int_lt(previous_entry, (uint64_t)datalist_iterator->timestamp);
	previous_entry = (uint64_t)datalist_iterator->timestamp;

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 0);
	ck_assert_int_eq(datalist_iterator->tx, 0);
	ck_assert_int_lt(previous_entry, (uint64_t)datalist_iterator->timestamp);

	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(top_list_correctly_orders_summed_interfaces)
{
	int ret;
	dbdatalist *datalist = NULL, *datalist_iterator = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);


	ret = db_addtraffic_dated("eth0", 301, 200, get_timestamp(2000, 2, 20, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("eth0", 151, 152, get_timestamp(2000, 2, 21, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("eth1", 300, 250, get_timestamp(2000, 2, 19, 0, 0));
	ck_assert_int_eq(ret, 1);

	ret = db_addtraffic_dated("eth1", 161, 162, get_timestamp(2000, 2, 21, 0, 0));
	ck_assert_int_eq(ret, 1);

	// more or equal number of entries requested than what is in the database
	ret = db_getdata(&datalist, &datainfo, "eth0+eth1", "top", 10);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(datainfo.count, 3);
	ck_assert_int_eq(datainfo.maxrx, 312);
	ck_assert_int_eq(datainfo.maxtx, 314);
	ck_assert_int_eq(datainfo.minrx, 300);
	ck_assert_int_eq(datainfo.mintx, 200);

	datalist_iterator = datalist;

	ck_assert_int_eq(datalist_iterator->rx, 312);
	ck_assert_int_eq(datalist_iterator->tx, 314);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 300);
	ck_assert_int_eq(datalist_iterator->tx, 250);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 301);
	ck_assert_int_eq(datalist_iterator->tx, 200);

	dbdatalistfree(&datalist);

	// less entries requested than is in the database, verify that order is correctly evaluated as
	// sum of values of all entries instead of only those that would end up on the top list as standalone
	// values, 2000-02-20 being such case in the input data
	ret = db_getdata(&datalist, &datainfo, "eth0+eth1", "top", 2);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_eq(datainfo.count, 2);
	ck_assert_int_eq(datainfo.maxrx, 312);
	ck_assert_int_eq(datainfo.maxtx, 314);
	ck_assert_int_eq(datainfo.minrx, 300);
	ck_assert_int_eq(datainfo.mintx, 250);

	datalist_iterator = datalist;

	ck_assert_int_eq(datalist_iterator->rx, 312);
	ck_assert_int_eq(datalist_iterator->tx, 314);

	datalist_iterator = datalist_iterator->next;

	ck_assert_int_eq(datalist_iterator->rx, 300);
	ck_assert_int_eq(datalist_iterator->tx, 250);

	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinterfacebyalias_sets_nothing_when_there_is_no_match)
{
	int ret;
	char interface[32];

	interface[0] = '\0';
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_setinterfacebyalias(interface, "internet", 1);
	ck_assert_int_eq(ret, 0);
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinterfacebyalias_can_set)
{
	int ret;
	char interface[32];

	interface[0] = '\0';
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth0", "lan");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth1", "internet");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth2");
	ck_assert_int_eq(ret, 1);

	ret = db_setinterfacebyalias(interface, "internet", 1);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth1");

	ret = db_setinterfacebyalias(interface, "lan", 1);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth0");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinterfacebyalias_sets_highest_traffic_interface_if_alias_is_not_unique)
{
	int ret;
	char interface[32];

	interface[0] = '\0';
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth0", "notnet");
	ck_assert_int_eq(ret, 1);

	ret = db_settotal("eth0", 2, 2);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth12");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth12", "notnet");
	ck_assert_int_eq(ret, 1);

	ret = db_settotal("eth12", 2, 3);
	ck_assert_int_eq(ret, 1);

	ret = db_setinterfacebyalias(interface, "notnet", 1);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 5);
	ck_assert_str_eq(interface, "eth12");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinterfacebyalias_can_be_case_insensitive)
{
	int ret;
	char interface[32];

	interface[0] = '\0';
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth0", "LAN");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth1", "Internet");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth2");
	ck_assert_int_eq(ret, 1);

	ret = db_setinterfacebyalias(interface, "internet", 1);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "lan", 1);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "internet", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth1");

	ret = db_setinterfacebyalias(interface, "lan", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth0");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_setinterfacebyalias_can_match_prefix)
{
	int ret;
	char interface[32];

	interface[0] = '\0';
	ck_assert_int_eq(strlen(interface), 0);

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth0", "LAN");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	ret = db_setalias("eth1", "Internet");
	ck_assert_int_eq(ret, 1);

	ret = db_addinterface("eth2");
	ck_assert_int_eq(ret, 1);

	ret = db_setinterfacebyalias(interface, "in", 1);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "la", 1);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "in", 2);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "la", 2);
	ck_assert_int_eq(ret, 0);

	ret = db_setinterfacebyalias(interface, "in", 3);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth1");

	ret = db_setinterfacebyalias(interface, "la", 3);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(strlen(interface), 4);
	ck_assert_str_eq(interface, "eth0");

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_does_nothing_when_nothing_is_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_fiveminutes_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.fiveminutehours = 0;

	ck_assert_int_eq(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_hours_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.hourlydays = 0;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_eq(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_days_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.dailydays = 0;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_eq(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_months_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.monthlymonths = 0;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_eq(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_years_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.yearlyyears = 0;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_eq(cfg.yearlyyears, 0);
	ck_assert_int_ne(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removedisabledresolutionentries_removes_top_days_when_disabled)
{
	int ret;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);

	cfg.topdayentries = 0;

	ck_assert_int_ne(cfg.fiveminutehours, 0);
	ck_assert_int_ne(cfg.hourlydays, 0);
	ck_assert_int_ne(cfg.dailydays, 0);
	ck_assert_int_ne(cfg.monthlymonths, 0);
	ck_assert_int_ne(cfg.yearlyyears, 0);
	ck_assert_int_eq(cfg.topdayentries, 0);

	ck_assert_int_eq(db_addtraffic("eth0", 12, 34), 1);

	ret = db_removedisabledresolutionentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata(&datalist, &datainfo, "eth0", "fiveminute", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "hour", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "day", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "month", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "year", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_gt(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_getdata(&datalist, &datainfo, "eth0", "top", 2);
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 0);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_fiveminute_entries)
{
	int ret, h, m;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.fiveminutehours = 2;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (h = 12; h <= 14; h++) {
		for (m = 0; m <= 55; m+=5) {
			ret = db_addtraffic_dated("eth0", 1, 2, get_timestamp(2000, 3, 3, h, m));
			ck_assert_int_eq(ret, 1);
			ret = db_addtraffic_dated("eth1", 3, 7, get_timestamp(2000, 3, 3, h, m));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 24);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 24);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_fiveminute_entries)
{
	int ret, h, m;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.fiveminutehours = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (h = 12; h <= 14; h++) {
		for (m = 0; m <= 55; m+=5) {
			ret = db_addtraffic_dated("eth0", 1, 2, get_timestamp(2000, 3, 3, h, m));
			ck_assert_int_eq(ret, 1);
			ret = db_addtraffic_dated("eth1", 3, 7, get_timestamp(2000, 3, 3, h, m));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	cfg.fiveminutehours = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "fiveminute", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 36);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_hour_entries)
{
	int ret, d, h;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.hourlydays = 2;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 2; d <= 6; d++) {
		for (h = 0; h <= 23; h++) {
			ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, h, 0));
			ck_assert_int_eq(ret, 1);
			if (d >= 3) {
				ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, h, 0));
				ck_assert_int_eq(ret, 1);
			}
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 120);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 96);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 48);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 48);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_hour_entries)
{
	int ret, d, h;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.hourlydays = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 2; d <= 6; d++) {
		for (h = 0; h <= 23; h++) {
			ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, h, 0));
			ck_assert_int_eq(ret, 1);
			if (d >= 3) {
				ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, h, 0));
				ck_assert_int_eq(ret, 1);
			}
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 120);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 96);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 120);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 96);
	dbdatalistfree(&datalist);

	cfg.hourlydays = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 120);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "hour", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 96);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_day_entries)
{
	int ret, d;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.dailydays = 2;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 5; d <= 21; d++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (d >= 10) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 2);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 2);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_day_entries)
{
	int ret, d;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.dailydays = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 5; d <= 21; d++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (d >= 10) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	cfg.dailydays = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "day", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_month_entries)
{
	int ret, m;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.monthlymonths = 4;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (m = 1; m <= 10; m++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, m, 10, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (m >= 6) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, m, 10, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 5);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 4);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_month_entries)
{
	int ret, m;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.monthlymonths = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (m = 1; m <= 10; m++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, m, 10, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (m >= 6) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, m, 10, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 5);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 5);
	dbdatalistfree(&datalist);

	cfg.monthlymonths = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "month", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 5);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_year_entries)
{
	int ret, y;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.yearlyyears = 10;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (y = 1995; y <= 2021; y++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(y, 1, 1, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (y >= 2000) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(y, 1, 1, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 27);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 22);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 10);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_year_entries)
{
	int ret, y;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.yearlyyears = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (y = 1995; y <= 2021; y++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(y, 1, 1, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (y >= 2000) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(y, 1, 1, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 27);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 22);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 27);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 22);
	dbdatalistfree(&datalist);

	cfg.yearlyyears = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 27);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "year", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 22);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_top_entries)
{
	int ret, d;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.topdayentries = 6;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 5; d <= 21; d++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (d >= 10) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_remove_top_entries_with_utc)
{
	int ret, d;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.useutc = 1;
	cfg.topdayentries = 6;
	cfg.dbtzmodifier[0] = '\0';

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);

	for (d = 5; d <= 21; d++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, 12, 0));
		ck_assert_int_eq(ret, 1);
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 6);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

START_TEST(db_removeoldentries_can_be_configured_to_not_touch_top_entries)
{
	int ret, d;
	dbdatalist *datalist = NULL;
	dbdatalistinfo datainfo;

	cfg.topdayentries = -1;

	ret = db_open_rw(1);
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth0");
	ck_assert_int_eq(ret, 1);
	ret = db_addinterface("eth1");
	ck_assert_int_eq(ret, 1);

	for (d = 5; d <= 21; d++) {
		ret = db_addtraffic_dated("eth0", 3, 5, get_timestamp(2000, 3, d, 12, 0));
		ck_assert_int_eq(ret, 1);
		if (d >= 10) {
			ret = db_addtraffic_dated("eth1", 1, 9, get_timestamp(2000, 3, d, 12, 0));
			ck_assert_int_eq(ret, 1);
		}
	}

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	cfg.topdayentries = 0;

	ret = db_removeoldentries();
	ck_assert_int_eq(ret, 1);

	ret = db_getdata_range(&datalist, &datainfo, "eth0", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 17);
	dbdatalistfree(&datalist);

	ret = db_getdata_range(&datalist, &datainfo, "eth1", "top", 0, "", "");
	ck_assert_int_eq(ret, 1);
	ck_assert_int_eq(datainfo.count, 12);
	dbdatalistfree(&datalist);

	ret = db_close();
	ck_assert_int_eq(ret, 1);
}
END_TEST

void add_dbsql_tests(Suite *s)
{
	TCase *tc_dbsql = tcase_create("DB SQL");
	tcase_add_checked_fixture(tc_dbsql, setup, teardown);
	tcase_add_unchecked_fixture(tc_dbsql, setup, teardown);
	tcase_add_test(tc_dbsql, db_close_does_no_harm_when_db_is_already_closed);
	tcase_add_test(tc_dbsql, db_open_rw_can_create_database_if_file_does_not_exist);
	tcase_add_test(tc_dbsql, db_open_ro_cannot_create_a_database);
	tcase_add_test(tc_dbsql, db_getinfo_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_getinfo_fails_with_nonexisting_name);
	tcase_add_test(tc_dbsql, db_getinfo_can_get_dbversion);
	tcase_add_test(tc_dbsql, db_setinfo_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_setinfo_can_set_infos);
	tcase_add_test(tc_dbsql, db_setinfo_can_update_infos);
	tcase_add_test(tc_dbsql, db_setinfo_can_not_update_nonexisting_name);
	tcase_add_test(tc_dbsql, db_setinfo_can_insert_when_formatted_sql_exceeds_128_bytes);
	tcase_add_test(tc_dbsql, db_setinfo_can_insert_when_quoted_sql_exceeds_128_bytes);
	tcase_add_test(tc_dbsql, db_addtraffic_with_no_traffic_does_nothing);
	tcase_add_test(tc_dbsql, db_addtraffic_can_add_traffic_and_interfaces);
	tcase_add_test(tc_dbsql, db_addtraffic_can_add_traffic_and_interfaces_utc);
	tcase_add_test(tc_dbsql, db_addtraffic_adds_traffic_to_different_data_types);
	tcase_add_test(tc_dbsql, db_addtraffic_does_not_add_traffic_to_disabled_data_types);
	tcase_add_test(tc_dbsql, db_addtraffic_dated_does_not_touch_updated_time);
	tcase_add_test(tc_dbsql, db_getinterfacecount_counts_interfaces);
	tcase_add_test(tc_dbsql, db_getinterfacecountbyname_counts_interfaces);
	tcase_add_test(tc_dbsql, db_setactive_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_setactive_fails_if_interface_does_not_exist_in_database);
	tcase_add_test(tc_dbsql, db_setactive_can_change_interface_activity_status);
	tcase_add_test(tc_dbsql, db_setalias_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_setalias_fails_if_interface_does_not_exist_in_database);
	tcase_add_test(tc_dbsql, db_setalias_can_change_interface_alias);
	tcase_add_test(tc_dbsql, db_setupdated_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_setupdated_fails_if_interface_does_not_exist_in_database);
	tcase_add_test(tc_dbsql, db_setupdated_can_change_updated);
	tcase_add_test(tc_dbsql, db_addinterface_fails_with_no_open_db);
	tcase_add_test(tc_dbsql, db_addinterface_can_add_interfaces);
	tcase_add_test(tc_dbsql, db_addinterface_can_not_add_same_interface_twice);
	tcase_add_test(tc_dbsql, db_removeinterface_knows_if_interface_exists);
	tcase_add_test(tc_dbsql, db_removeinterface_can_remove_interfaces);
	tcase_add_test(tc_dbsql, db_renameinterface_knows_if_interface_exists);
	tcase_add_test(tc_dbsql, db_renameinterface_can_rename_interfaces);
	tcase_add_test(tc_dbsql, db_getcounters_with_no_interface);
	tcase_add_test(tc_dbsql, db_setcounters_with_no_interface);
	tcase_add_test(tc_dbsql, db_interface_info_manipulation);
	tcase_add_test(tc_dbsql, db_getiflist_lists_interfaces);
	tcase_add_test(tc_dbsql, db_getiflist_orders_interfaces);
	tcase_add_test(tc_dbsql, db_maintenance_does_not_fault);
	tcase_add_test(tc_dbsql, db_data_can_be_inserted);
	tcase_add_test(tc_dbsql, db_data_can_be_retrieved);
	tcase_add_test(tc_dbsql, db_data_can_be_inserted_utc);
	tcase_add_test(tc_dbsql, db_data_can_be_retrieved_utc);
	tcase_add_test(tc_dbsql, db_fatal_errors_get_detected);
	tcase_add_test(tc_dbsql, db_validate_with_valid_version);
	tcase_add_test(tc_dbsql, db_validate_with_no_version);
	tcase_add_test(tc_dbsql, db_validate_with_low_version);
	tcase_add_test(tc_dbsql, db_validate_with_high_version);
	tcase_add_test(tc_dbsql, db_getdata_returns_data_in_order_regardless_of_input_order);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_without_range_defined);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_matching_existing_data);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_past_existing_data);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_limiting_begin_and_end);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_limiting_begin);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_limiting_begin_with_limit);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_limiting_end);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_limiting_end_with_limit);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_on_same_month);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_months_with_range_past_first_day_of_month);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_without_range_defined);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_matching_existing_data);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_past_existing_data);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_limiting_begin_and_end);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_limiting_begin);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_limiting_begin_with_limit);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_limiting_end);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_limiting_end_with_limit);
	tcase_add_test(tc_dbsql, db_getdata_range_can_get_hours_with_range_on_same_hour);
	tcase_add_test(tc_dbsql, db_getdata_range_percentile_groups_half_hour_timezone_hours);
	tcase_add_test(tc_dbsql, db_getdata_range_percentile_aligns_group_timestamps_to_hour);
	tcase_add_test(tc_dbsql, db_getdata_range_with_merged_interfaces);
	tcase_add_test(tc_dbsql, db_getdata_range_with_long_merged_interfaces);
	tcase_add_test(tc_dbsql, db_addtraffic_without_monthrotate);
	tcase_add_test(tc_dbsql, db_addtraffic_with_monthrotate);
	tcase_add_test(tc_dbsql, db_addtraffic_with_monthrotate_when_dst_changes);
	tcase_add_test(tc_dbsql, db_addtraffic_without_monthrotate_utc);
	tcase_add_test(tc_dbsql, db_addtraffic_with_monthrotate_utc);
	tcase_add_test(tc_dbsql, db_timestamps_roundtrip_with_utc_on_non_utc_host);
	tcase_add_test(tc_dbsql, db_insertdata_hour_stores_utc_hour);
	tcase_add_test(tc_dbsql, db_get_date_generator_can_generate_dates);
	tcase_add_test(tc_dbsql, db_get_date_generator_can_generate_dates_with_monthrotate);
	tcase_add_test(tc_dbsql, db_get_date_generator_can_generate_dates_utc);
	tcase_add_test(tc_dbsql, db_get_date_generator_can_generate_dates_with_monthrotate_utc);
	tcase_add_test(tc_dbsql, getifaceinquery_does_not_mess_regular_interfaces);
	tcase_add_test(tc_dbsql, getifaceinquery_can_create_merge_queries);
	tcase_add_test(tc_dbsql, getifaceinquery_can_create_merge_query_longer_than_single_interface_maxlen);
	tcase_add_test(tc_dbsql, getifaceinquery_does_not_tolerate_nonsense);
	tcase_add_test(tc_dbsql, db_getinterfaceid_can_get_ids);
	tcase_add_test(tc_dbsql, db_getinterfaceidin_can_get_in_groups);
	tcase_add_test(tc_dbsql, db_getinterfaceidin_can_handle_error_situations);
	tcase_add_test(tc_dbsql, db_getinterfaceidin_can_handle_long_merge_within_parameter_limit);
	tcase_add_test(tc_dbsql, db_getinterfacecountbyname_can_handle_max_length_merge);
	tcase_add_test(tc_dbsql, db_getinterfaceinfo_can_handle_interface_merges);
	tcase_add_test(tc_dbsql, db_interface_merge_can_use_suffix_wildcards);
	tcase_add_test(tc_dbsql, db_interface_merge_can_use_aliases);
	tcase_add_test(tc_dbsql, db_getinterfaceinfo_can_handle_interface_merges_with_long_name);
	tcase_add_test(tc_dbsql, db_getinterfaceinfo_can_handle_invalid_input);
	tcase_add_test(tc_dbsql, db_getinterfaceinfo_returns_error_when_query_step_fails);
	tcase_add_test(tc_dbsql, db_getinterfacecountbyname_returns_error_when_query_step_fails);
	tcase_add_test(tc_dbsql, getqueryinterfacecount_can_count);
	tcase_add_test(tc_dbsql, getqueryinterfacecount_can_reject_query_due_to_some_characters);
	tcase_add_test(tc_dbsql, top_list_returns_items_in_correct_order);
	tcase_add_test(tc_dbsql, top_list_correctly_orders_summed_interfaces);
	tcase_add_test(tc_dbsql, db_setinterfacebyalias_sets_nothing_when_there_is_no_match);
	tcase_add_test(tc_dbsql, db_setinterfacebyalias_can_set);
	tcase_add_test(tc_dbsql, db_setinterfacebyalias_sets_highest_traffic_interface_if_alias_is_not_unique);
	tcase_add_test(tc_dbsql, db_setinterfacebyalias_can_be_case_insensitive);
	tcase_add_test(tc_dbsql, db_setinterfacebyalias_can_match_prefix);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_does_nothing_when_nothing_is_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_fiveminutes_when_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_hours_when_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_days_when_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_months_when_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_years_when_disabled);
	tcase_add_test(tc_dbsql, db_removedisabledresolutionentries_removes_top_days_when_disabled);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_fiveminute_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_fiveminute_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_hour_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_hour_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_day_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_day_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_month_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_month_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_year_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_year_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_top_entries);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_remove_top_entries_with_utc);
	tcase_add_test(tc_dbsql, db_removeoldentries_can_be_configured_to_not_touch_top_entries);
	suite_add_tcase(s, tc_dbsql);
}
