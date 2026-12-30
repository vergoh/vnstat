#include "common.h"
#include "dbsql.h"
#include "iflist.h"
#include "dbmerge.h"

static void dbmerge_print_dstdb_open_error(const char *dstdbfile)
{
	if (db_errcode) {
		if (db != NULL) {
			printf("Error: Failed to open destination database \"%s\": %s\n", dstdbfile, sqlite3_errmsg(db));
		} else {
			printf("Error: Failed to open destination database \"%s\" (%d).\n", dstdbfile, db_errcode);
		}
	} else if (errno != 0) {
		printf("Error: Failed to open destination database \"%s\": %s\n", dstdbfile, strerror(errno));
	} else {
		printf("Error: Failed to open destination database \"%s\".\n", dstdbfile);
	}
}

int dbmerge(const char *srcdbfile, const char *srciface, const char *dstdbfile, const char *dstiface, const int execute)
{
	int newdb = 0, i = 0, result = 0, ret = 0;
	size_t maxlen = 11; // strlen("Destination") by default as it's the longest header
	iflist *srcdbifl = NULL, *dstdbifl = NULL, *dbifl_i = NULL;
	sqlite3 *srcdb = NULL, *dstdb = NULL;
	struct stat dststat;

	if (!db_open_filename(srcdbfile, 0, 1)) {
		return 0;
	}
	srcdb = db;

	printf("     Source: %s\n", srcdbfile);

	if (strlen(srciface) > 0) {
		if (!db_getinterfacecountbyname(srciface)) {
			printf("Error: Source interface \"%s\" not found in source database.\n", srciface);
			goto cleanup;
		} else {
			if (strlen(srciface) > maxlen) {
				maxlen = strlen(srciface);
			}
		}
	} else {
		if (db_getiflist(&srcdbifl) <= 0) {
			printf("Error: Source database \"%s\" has no interfaces.\n", srcdbfile);
			goto cleanup;
		} else {
			dbifl_i = srcdbifl;
			while (dbifl_i != NULL) {
				if (strlen(dbifl_i->interface) > maxlen) {
					maxlen = strlen(dbifl_i->interface);
				}
				dbifl_i = dbifl_i->next;
			}
		}
	}
	if (!execute) {
		db = srcdb;
		db_close();
		srcdb = NULL;
	} else {
		db = NULL;
	}

	if (stat(dstdbfile, &dststat) != 0) {
		if (errno == ENOENT) {
			newdb = 1;
		} else {
			printf("Error: Failed to inspect destination database \"%s\": %s\n", dstdbfile, strerror(errno));
			goto cleanup;
		}
	} else if (dststat.st_size == 0) {
		newdb = 1;
	}

	if (!newdb) {
		if (!db_open_filename(dstdbfile, 0, !execute)) {
			dbmerge_print_dstdb_open_error(dstdbfile);
			if (db != NULL && db != srcdb) {
				dstdb = db;
			}
			goto cleanup;
		}
		dstdb = db;
		if (db_getiflist(&dstdbifl) < 0) {
			goto cleanup;
		}
	} else if (execute) {
		if (!db_open_filename(dstdbfile, 1, 0)) {
			dbmerge_print_dstdb_open_error(dstdbfile);
			if (db != NULL && db != srcdb) {
				dstdb = db;
			}
			goto cleanup;
		}
		dstdb = db;
		if (db_getiflist(&dstdbifl) < 0) {
			goto cleanup;
		}
	}

	if (strlen(dstiface) > maxlen) {
		maxlen = strlen(dstiface);
	}

	maxlen += 4; // column padding

	printf("Destination: %s\n\n", dstdbfile);

	printf("%-*s %-*s Action\n", (int)maxlen, "Source", (int)maxlen, "Destination");
	for (i = 0; i <= (int)maxlen*2+7; i++) { // 7 = strlen(" Action")
		printf("-");
	}
	printf("\n");

	if (strlen(srciface) > 0) {
		if (strlen(dstiface) > 0) {
			printf("%-*s %-*s ", (int)maxlen, srciface, (int)maxlen, dstiface);
			if (iflistsearch(&dstdbifl, dstiface)) {
				printf("%6s\n", "merge");
			} else {
				printf("%6s\n", "copy");
			}
			if (execute) {
				result = mergeinterface(srcdb, srciface, dstdb, dstiface);
			}
		} else {
			printf("%-*s %-*s ", (int)maxlen, srciface, (int)maxlen, srciface);
			if (iflistsearch(&dstdbifl, srciface)) {
				printf("%6s\n", "merge");
			} else {
				printf("%6s\n", "copy");
			}
			if (execute) {
				result = mergeinterface(srcdb, srciface, dstdb, srciface);
			}
		}
	} else {
		dbifl_i = srcdbifl;
		while (dbifl_i != NULL) {
			printf("%-*s %-*s ", (int)maxlen, dbifl_i->interface, (int)maxlen, dbifl_i->interface);
			if (!newdb && iflistsearch(&dstdbifl, dbifl_i->interface)) {
				printf("%6s\n", "merge");
			} else {
				printf("%6s\n", "copy");
			}
			if (execute) {
				result = mergeinterface(srcdb, dbifl_i->interface, dstdb, dbifl_i->interface);
				if (!result) {
					break;
				}
			}
			dbifl_i = dbifl_i->next;
		}
	}

	if (!execute) {
		printf("\nSource database will not be modified.\n");
		if (newdb) {
			printf("New database for destination will be created.\n");
		} else {
			printf("It's recommended to take a backup of the destination database as the merge operation cannot be reversed.\n");
		}
		printf("Add --force once ready to execute the merge.\n");
		ret = 1;
	} else if (result) {
		printf("\nMerge complete successfully.\n");
		ret = 1;
	} else {
		printf("\nMerge failed.\n");
	}

cleanup:
	iflistfree(&srcdbifl);
	iflistfree(&dstdbifl);
	if (dstdb != NULL) {
		db = dstdb;
		db_close();
		dstdb = NULL;
	}
	if (srcdb != NULL) {
		db = srcdb;
		db_close();
		srcdb = NULL;
	}
	db = NULL;

	return ret;
}

int mergeinterface(sqlite3 *srcdb, const char *srciface, sqlite3 *dstdb, const char *dstiface)
{
	int i;
	interfaceinfo srcifinfo, dstifinfo;
	sqlite3_int64 dstifaceid = 0;
	dbdatalist *datalist = NULL, *datalist_i = NULL;
	dbdatalistinfo datainfo;
	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year", "top"};

	timeused_debug(__func__, 1);

	db = srcdb;
	if (!db_getinterfaceinfo(srciface, &srcifinfo)) {
		printf("Error: Failed to get interface information for source interface \"%s\".\n", srciface);
		return 0;
	}

	db = dstdb;
	if (!db_begintransaction()) {
		return 0;
	}

	dstifaceid = db_getinterfaceid(dstiface, 1);
	if (dstifaceid == 0) {
		printf("Error: Failed to get interface id for destination interface \"%s\".\n", dstiface);
		db_rollbacktransaction();
		return 0;
	}

	if (!db_getinterfaceinfo(dstiface, &dstifinfo)) {
		printf("Error: Failed to get interface information for destination interface \"%s\".\n", dstiface);
		db_rollbacktransaction();
		return 0;
	}

	if (srcifinfo.created < dstifinfo.created) {
		if (!db_setcreation(dstiface, srcifinfo.created)) {
			printf("Error: Failed to set destination interface \"%s\" creation time.\n", dstiface);
			db_rollbacktransaction();
			return 0;
		}
		if (!db_setalias(dstiface, srcifinfo.alias)) {
			printf("Error: Failed to set destination interface \"%s\" alias.\n", dstiface);
			db_rollbacktransaction();
			return 0;
		}
	}

	if (srcifinfo.updated > dstifinfo.updated || (dstifinfo.rxcounter == 0 && dstifinfo.txcounter == 0)) {
		if (!db_setupdated(dstiface, srcifinfo.updated)) {
			printf("Error: Failed to set destination interface \"%s\" update timestamp.\n", dstiface);
			db_rollbacktransaction();
			return 0;
		}
		if (!db_setcounters(dstiface, srcifinfo.rxcounter, srcifinfo.txcounter)) {
			printf("Error: Failed to set destination interface \"%s\" counters.\n", dstiface);
			db_rollbacktransaction();
			return 0;
		}
	}

	if (!db_settotal(dstiface, srcifinfo.rxtotal+dstifinfo.rxtotal, srcifinfo.txtotal+dstifinfo.txtotal)) {
		printf("Error: Failed to set destination interface \"%s\" traffic totals.\n", dstiface);
		db_rollbacktransaction();
		return 0;
	}

	for (i = 0; i < 6; i++) {
		db = srcdb;
		if (!db_getdata(&datalist, &datainfo, srciface, datatables[i], 0)) {
			printf("Error: Failed to fetch %s data for source interface \"%s\".\n", datatables[i], srciface);
			db = dstdb;
			db_rollbacktransaction();
			return 0;
		}

		if (debug)
			printf("%u x %s\n", datainfo.count, datatables[i]);

		db = dstdb;
		datalist_i = datalist;
		while (datalist_i != NULL) {
			if (!mergedata(datatables[i], dstifaceid, datalist_i->rx, datalist_i->tx, datalist_i->timestamp)) {
				printf("Error: Failed to merge %s data to destination interface \"%s\",\n", datatables[i], dstiface);
				dbdatalistfree(&datalist);
				db_rollbacktransaction();
				return 0;
			}
			datalist_i = datalist_i->next;
		}
		dbdatalistfree(&datalist);
	}

	if (!db_committransaction()) {
		return 0;
	}

	timeused_debug(__func__, 0);
	return 1;
}

int mergedata(const char *table, const sqlite3_int64 ifaceid, const uint64_t rx, const uint64_t tx, const time_t timestamp)
{
	int i, tableindex = -1;
	char sql[1024], entrydate[64], *dgen;
	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year", "top"};

	for (i = 0; i < 6; i++) {
		if (strcmp(table, datatables[i]) == 0) {
			tableindex = i;
			break;
		}
	}

	if (tableindex == -1) {
		printf("Error: Invalid database table \"%s\" for data merge.\n", table);
		return 0;
	}

	if (timestamp == 0) {
		printf("Error: Invalid timestamp %" PRId64 " for data merge.\n", (int64_t)timestamp);
		return 0;
	}

	snprintf(entrydate, 64, "datetime(%" PRId64 ", 'unixepoch')", (int64_t)timestamp);
	dgen = db_get_date_generator(tableindex, 1, entrydate);

	sqlite3_snprintf(1024, sql, "insert or ignore into %s (interface, date, rx, tx) values (%" PRId64 ", %s, 0, 0)", table, (int64_t)ifaceid, dgen);
	if (!db_exec(sql)) {
		return 0;
	}

	sqlite3_snprintf(1024, sql, "update %s set rx=rx+%" PRIu64 ", tx=tx+%" PRIu64 " where interface=%" PRId64 " and date=%s", table, rx, tx, (int64_t)ifaceid, dgen);
	if (!db_exec(sql)) {
		return 0;
	}

	return 1;
}
