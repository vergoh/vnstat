#include "common.h"
#include "misc.h"
#include "iflist.h"
#include "dbsql.h"

/* global db */
sqlite3 *db;
int db_errcode;
int db_intransaction;

/* query buffer for functions that need to build queries for up to 128 interfaces, */
/* each id up to 19 digits + a 255-character merge string + the longest date filtered template */
#define SQLBUFLEN 4096

/* portion of a query copied into errorstring (1024 bytes), the shorter of the two */
/* prefixes in db_getdata_range leaves 946 bytes, keep the fragment under that */
#define SQLERRLEN 900

/* resolved interface id list pasted into queries that use SQLBUFLEN */
#define MERGEDIDLISTMAX 3072

/* SQLite treats stored datetime strings as UTC for unix conversion unless 'utc' is used */
static const char *db_get_unixtime_modifier(void)
{
	if (cfg.useutc) {
		return "";
	}
	return ", 'utc'";
}

static int queryinterfacepartisvalid(const char *part, const unsigned int len);
static int ifacepartmatches(const char *name, const char *part, const unsigned int partlen);
static int resolveifacemerge(const char *input, iflist **matched);
static char *matchedidlist(iflist *matched);
static unsigned int idlistcount(const char *ids);
static char *appendunresolvedaliasids(const char *input, char *ids);

int db_open_ro(void)
{
	return db_open(0, 1);
}

int db_open_rw(const int createifnotfound)
{
	return db_open(createifnotfound, 0);
}

int db_open(const int createifnotfound, const int readonly)
{
	char dbfilename[530];

	if (strlen(cfg.dbfile) > 0) {
		strncpy_nt(dbfilename, cfg.dbfile, 530);
	} else {
#ifdef CHECK_VNSTAT
		/* use ram based database when testing for shorter test execution times by reducing disk i/o */
		snprintf(dbfilename, 530, ":memory:");
#else
		snprintf(dbfilename, 530, "%s/%s", cfg.dbdir, DATABASEFILE);
		strncpy_nt(cfg.dbfile, dbfilename, 530);
#endif
	}

	return db_open_filename(dbfilename, createifnotfound, readonly);
}

int db_open_filename(const char *dbfilename, const int createifnotfound, const int readonly)
{
	int rc, createdb = 0;
	struct stat filestat;

	if (strcmp(dbfilename, ":memory:") == 0) {
		createdb = 1;
	} else {
		if (db != NULL) {
			return 1;
		}

		/* create database if file doesn't exist */
		if (stat(dbfilename, &filestat) != 0) {
			if (errno == ENOENT && createifnotfound && !readonly) {
				createdb = 1;
				if (debug)
					printf("\"%s\" doesn't exist, creating new database\n", dbfilename);
			} else {
				if (debug)
					printf("Error (debug): Handling database \"%s\" failed: %s\n", dbfilename, strerror(errno));
				return 0;
			}
		} else {
			if (filestat.st_size == 0) {
				if (createifnotfound) {
					createdb = 1;
					if (debug)
						printf("\"%s\" exists but is 0 sized, creating new database\n", dbfilename);
				} else {
					printf("Error: Database \"%s\" contains 0 bytes and isn't a valid database, exiting.\n", dbfilename);
					exit(EXIT_FAILURE);
				}
			}
		}
	}

	db_errcode = 0;
	db_intransaction = 0;
	if (readonly) {
		rc = sqlite3_open_v2(dbfilename, &db, SQLITE_OPEN_READONLY, NULL);
	} else {
		rc = sqlite3_open_v2(dbfilename, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL);
	}

	if (rc) {
		db_errcode = rc;
		if (debug)
			printf("Error (debug): Can't open database \"%s\": %s\n", dbfilename, sqlite3_errmsg(db));
		return 0;
	} else {
		if (debug)
			printf("Database \"%s\" open (ro: %d)\n", dbfilename, readonly);
	}

	if (createdb) {
#ifndef CHECK_VNSTAT
		if (!spacecheck(cfg.dbdir)) {
			printf("Error: Not enough free diskspace available in \"%s\", exiting.\n", cfg.dbdir);
			db_close();
			exit(EXIT_FAILURE);
		}
#endif
		if (!db_create()) {
			if (debug)
				printf("Error (debug): Creating database \"%s\" structure failed\n", dbfilename);
			db_close();
			return 0;
		} else {
			if (debug)
				printf("Database \"%s\" structure created\n", dbfilename);
			if (!db_setinfo("dbversion", SQLDBVERSION, 1)) {
				if (debug)
					printf("Error (debug): Writing version info to database \"%s\" failed\n", dbfilename);
				db_close();
				return 0;
			}
		}
	}

	/* set pragmas */
	if (!readonly) {
		sqlite3_busy_timeout(db, cfg.updateinterval * 1000);
		if (!db_setpragmas()) {
			db_close();
			return 0;
		}
	} else {
		/* set busy timeout when database is open in read-only mode */
		sqlite3_busy_timeout(db, DBREADTIMEOUTSECS * 1000);
	}

	if (!createdb) {
		if (!db_validate(readonly)) {
			db_close();
			return 0;
		}
	}

	if (createifnotfound && !readonly) {
		if (!db_setinfo("vnstatversion", getversion(), 1)) {
			db_close();
			return 0;
		}
	}

	return 1;
}

int db_validate(const int readonly)
{
	int dbversion, currentversion;

	db_errcode = 0;
	dbversion = atoi(db_getinfo("dbversion"));
	if (db_errcode) {
		return 0;
	}

	currentversion = atoi(SQLDBVERSION);

	if (debug) {
		printf("Database version \"%d\", current version \"%d\"\n", dbversion, currentversion);
	}

	if (dbversion == currentversion) {
		return 1;

	} else if (dbversion == 0) {
		printf("Error: Database version \"%d\" suggests error situation in database, exiting.\n", dbversion);
		return 0;

	} else if (dbversion > currentversion) {
		printf("Error: Database version \"%d\" is not supported. Support is available up to version \"%d\", exiting.\n", dbversion, currentversion);
		return 0;

	} else if (dbversion < currentversion) {
		if (readonly) {
			/* database upgrade actions should be performed here once needed */
			printf("Error: Unable to upgrade read-only database from version \"%d\" to \"%d\", exiting.\n", dbversion, currentversion);
			return 0;
		}
		/* database upgrade actions should be performed here once needed, then return 1 */
		/* however, since this is the first database version, always return 0 */
	}

	return 0;
}

int db_setpragmas(void)
{
	int rc;
	char sql[25];
	sqlite3_stmt *sqlstmt;

	/* enable use of foreign keys */
	if (!db_exec("PRAGMA foreign_keys = ON")) {
		return 0;
	}

	rc = sqlite3_prepare_v2(db, "PRAGMA foreign_keys", -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Exec prepare \"PRAGMA foreign_keys;\" failed (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}

	/* PRAGMA foreign_keys; is expected to return one row if the feature is supported */
	rc = sqlite3_step(sqlstmt);
	if (rc != SQLITE_ROW) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "PRAGMA foreign_keys returned no row (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		sqlite3_finalize(sqlstmt);
		return 0;
	}

	rc = sqlite3_finalize(sqlstmt);
	if (rc) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Exec finalize \"PRAGMA foreign_keys;\" failed (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}

#if HAVE_DECL_SQLITE_CHECKPOINT_RESTART
	/* set journal_mode */
	if (cfg.waldb) {
		if (!db_exec("PRAGMA journal_mode = WAL")) {
			return 0;
		}
	} else {
		if (!db_exec("PRAGMA journal_mode = DELETE")) {
			return 0;
		}
	}
#endif

	/* set synchronous */
	if (cfg.dbsynchronous == -1) {
#if HAVE_DECL_SQLITE_CHECKPOINT_RESTART
		if (cfg.waldb) {
			if (!db_exec("PRAGMA synchronous = 1")) {
				return 0;
			}
		} else {
			if (!db_exec("PRAGMA synchronous = 2")) {
				return 0;
			}
		}
#else
		if (!db_exec("PRAGMA synchronous = 2")) {
			return 0;
		}
#endif
	} else {
		snprintf(sql, 25, "PRAGMA synchronous = %d", cfg.dbsynchronous);
		if (!db_exec(sql)) {
			return 0;
		}
	}

	return 1;
}

int db_close(void)
{
	int rc;

	if (db == NULL) {
		return 1;
	}

	rc = sqlite3_close(db);
	if (rc == SQLITE_OK) {
		db = NULL;
		if (debug)
			printf("Database closed\n");
		return 1;
	} else {
		db_errcode = rc;
		if (debug)
			printf("Error (debug): Closing database failed (%d): %s\n", rc, sqlite3_errmsg(db));
		return 0;
	}
}

int db_exec(const char *sql)
{
	int rc;
	sqlite3_stmt *sqlstmt;

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Exec prepare failed (%d: %s): \"%s\"", rc, sqlite3_errmsg(db), sql);
		printe(PT_Error);
		return 0;
	}

	rc = sqlite3_step(sqlstmt);
	if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Exec step failed (%d: %s): \"%s\"", rc, sqlite3_errmsg(db), sql);
		printe(PT_Error);
		sqlite3_finalize(sqlstmt);
		return 0;
	}

	rc = sqlite3_finalize(sqlstmt);
	if (rc) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Exec finalize failed (%d: %s): \"%s\"", rc, sqlite3_errmsg(db), sql);
		printe(PT_Error);
		return 0;
	}

	return 1;
}

int db_create(void)
{
	int i;
	const char *constsql;
	char *sql;
	char buffer[32];
	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year", "top"};

	if (!db_begintransaction()) {
		return 0;
	}

	constsql = "CREATE TABLE info(\n"
		  "  id       INTEGER PRIMARY KEY,\n"
		  "  name     TEXT UNIQUE NOT NULL,\n"
		  "  value    TEXT NOT NULL)";

	if (!db_exec(constsql)) {
		db_rollbacktransaction();
		return 0;
	}

	constsql = "CREATE TABLE interface(\n"
		  "  id           INTEGER PRIMARY KEY,\n"
		  "  name         TEXT UNIQUE NOT NULL,\n"
		  "  alias        TEXT,\n"
		  "  active       INTEGER NOT NULL,\n"
		  "  created      DATE NOT NULL,\n"
		  "  updated      DATE NOT NULL,\n"
		  "  rxcounter    INTEGER NOT NULL,\n"
		  "  txcounter    INTEGER NOT NULL,\n"
		  "  rxtotal      INTEGER NOT NULL,\n"
		  "  txtotal      INTEGER NOT NULL)";

	if (!db_exec(constsql)) {
		db_rollbacktransaction();
		return 0;
	}

	sql = malloc(sizeof(char) * 512);
	for (i = 0; i < 6; i++) {
		sqlite3_snprintf(512, sql, "CREATE TABLE %s(\n"
								   "  id           INTEGER PRIMARY KEY,\n"
								   "  interface    INTEGER REFERENCES interface(id) ON DELETE CASCADE,\n"
								   "  date         DATE NOT NULL,\n"
								   "  rx           INTEGER NOT NULL,\n"
								   "  tx           INTEGER NOT NULL,\n"
								   "  CONSTRAINT u UNIQUE (interface, date))",
						 datatables[i]);

		if (!db_exec(sql)) {
			free(sql);
			db_rollbacktransaction();
			return 0;
		}
	}
	free(sql);

	snprintf(buffer, 32, "%" PRIu64 "", (uint64_t)MAX32);
	if (!db_setinfo("btime", buffer, 1)) {
		db_rollbacktransaction();
		return 0;
	}

	return db_committransaction();
}

int db_addinterface(const char *iface)
{
	char sql[256];

	if (!strlen(iface)) {
		return 0;
	}

	sqlite3_snprintf(256, sql, "insert into interface (name, active, created, updated, rxcounter, txcounter, rxtotal, txtotal) values ('%q', 1, datetime('now'%s), datetime('now'%s), 0, 0, 0, 0)", iface, cfg.dbtzmodifier, cfg.dbtzmodifier);
	return db_exec(sql);
}

int db_removeinterface(const char *iface)
{
	char sql[64];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(64, sql, "delete from interface where id=%" PRId64 "", (int64_t)ifaceid);
	return db_exec(sql);
}

int db_renameinterface(const char *iface, const char *newifname)
{
	char sql[128];
	sqlite3_int64 ifaceid = 0;

	if (!strlen(newifname)) {
		return 0;
	}

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(128, sql, "update interface set name='%q' where id=%" PRId64 "", newifname, (int64_t)ifaceid);
	return db_exec(sql);
}

uint64_t db_getinterfacecount(void)
{
	return db_getinterfacecountbyname("");
}

uint64_t db_getinterfacecountbyname(const char *iface)
{
	int rc;
	uint64_t result = 0;
	char sql[768], *inquery = NULL;
	sqlite3_stmt *sqlstmt;

	if (strchr(iface, '*') != NULL || strchr(iface, '%') != NULL) {
		iflist *matched = NULL;

		result = (uint64_t)resolveifacemerge(iface, &matched);
		iflistfree(&matched);
		return result;
	}

	if (strchr(iface, '+') == NULL) {
		if (strlen(iface) > 0) {
			sqlite3_snprintf(768, sql, "select count(*) from interface where name='%q'", iface);
		} else {
			sqlite3_snprintf(768, sql, "select count(*) from interface");
		}
	} else {
		inquery = getifaceinquery(iface);
		if (inquery == NULL) {
			return 0;
		}
		sqlite3_snprintf(768, sql, "select count(*) from interface where name in (%s)", inquery);
		free(inquery);
	}

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface count from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}
	if (sqlite3_column_count(sqlstmt) != 1) {
		return 0;
	}
	rc = sqlite3_step(sqlstmt);
	if (rc == SQLITE_ROW) {
		result = (uint64_t)sqlite3_column_int64(sqlstmt, 0);
	} else {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface count from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		sqlite3_finalize(sqlstmt);
		return 0;
	}
	sqlite3_finalize(sqlstmt);

	/* a merge is valid only when every part resolves to a distinct interface */
	if (strchr(iface, '+') != NULL && result != getqueryinterfacecount(iface)) {
		iflist *matched = NULL;

		result = (uint64_t)resolveifacemerge(iface, &matched);
		iflistfree(&matched);
	}

	return result;
}

sqlite3_int64 db_getinterfaceid(const char *iface, const int createifnotfound)
{
	int rc;
	char sql[128];
	sqlite3_int64 ifaceid = 0;
	sqlite3_stmt *sqlstmt;

	sqlite3_snprintf(128, sql, "select id from interface where name='%q'", iface);

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc == SQLITE_OK) {
		if (sqlite3_step(sqlstmt) == SQLITE_ROW) {
			ifaceid = sqlite3_column_int64(sqlstmt, 0);
		}
		sqlite3_finalize(sqlstmt);
	} else {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface id from database (\"name=\", %d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
	}

	if (ifaceid == 0 && createifnotfound) {
		if (!db_addinterface(iface)) {
			return 0;
		}
		ifaceid = sqlite3_last_insert_rowid(db);
	}

	return ifaceid;
}

char *db_getinterfaceidin(const char *iface)
{
	int rc;
	char sql[768], *result, *inquery;
	sqlite3_stmt *sqlstmt;

	result = NULL;
	if (strchr(iface, '*') != NULL || strchr(iface, '%') != NULL) {
		iflist *matched = NULL;

		if (resolveifacemerge(iface, &matched) == 0) {
			iflistfree(&matched);
			return NULL;
		}
		result = matchedidlist(matched);
		iflistfree(&matched);
		return result;
	}

	inquery = getifaceinquery(iface);
	if (inquery == NULL) {
		return NULL;
	}

	sqlite3_snprintf(768, sql, "select group_concat(id) from interface where name in (%s)", inquery);
	free(inquery);

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc == SQLITE_OK) {
		if (sqlite3_step(sqlstmt) == SQLITE_ROW) {
			if (sqlite3_column_text(sqlstmt, 0) != NULL) {
				result = strdup((const char *)sqlite3_column_text(sqlstmt, 0));
			}
		}
		sqlite3_finalize(sqlstmt);
	} else {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface id from database (\"name in\", %d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
	}

	/* same rule as db_getinterfacecountbyname(): every part must resolve and aliases are consulted only when enabled */
	if (strchr(iface, '+') != NULL) {
		unsigned int partcount;

		partcount = getqueryinterfacecount(iface);
		if (cfg.ifacematchmethod > 0 && idlistcount(result) != partcount) {
			result = appendunresolvedaliasids(iface, result);
		}
		if (idlistcount(result) != partcount) {
			free(result);
			return NULL;
		}
	}

	return result;
}

int db_setinterfacebyalias(char *iface, const char *alias, const int matchmethod)
{
	int rc;
	char sql[256];
	sqlite3_stmt *sqlstmt;

	switch (matchmethod) {
		// case sensitive
		case 1:
			sqlite3_snprintf(256, sql, "select name from interface where alias='%q' order by rxtotal+txtotal desc", alias);
			break;
		// case insensitive
		case 2:
			sqlite3_snprintf(256, sql, "select name from interface where alias='%q' collate nocase order by rxtotal+txtotal desc", alias);
			break;
		// case insensitive prefix
		case 3:
			sqlite3_snprintf(256, sql, "select name from interface where alias like '%q%%' collate nocase order by rxtotal+txtotal desc", alias);
			break;
		default:
			return 0;
	}

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface alias from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}

	if (sqlite3_column_count(sqlstmt) != 1) {
		return 0;
	}

	rc = 0;
	if (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		if (sqlite3_column_text(sqlstmt, 0) != NULL) {
			strncpy_nt(iface, (const char *)sqlite3_column_text(sqlstmt, 0), MAXIFLEN);
			rc++;
		}
	}
	sqlite3_finalize(sqlstmt);

	return rc;
}

int db_setactive(const char *iface, const int active)
{
	char sql[64];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(64, sql, "update interface set active=%d where id=%" PRId64 "", active, (int64_t)ifaceid);
	return db_exec(sql);
}

int db_setupdated(const char *iface, const time_t timestamp)
{
	char sql[256];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(256, sql, "update interface set updated=datetime(%" PRIu64 ", 'unixepoch'%s) where id=%" PRId64 "", (uint64_t)timestamp, cfg.dbtzmodifier, (int64_t)ifaceid);
	return db_exec(sql);
}

int db_setcounters(const char *iface, const uint64_t rxcounter, const uint64_t txcounter)
{
	char sql[256];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(256, sql, "update interface set rxcounter=%" PRIu64 ", txcounter=%" PRIu64 " where id=%" PRId64 "", rxcounter, txcounter, (int64_t)ifaceid);
	return db_exec(sql);
}

int db_getcounters(const char *iface, uint64_t *rxcounter, uint64_t *txcounter)
{
	int rc;
	char sql[128];
	sqlite3_int64 ifaceid = 0;
	sqlite3_stmt *sqlstmt;

	*rxcounter = *txcounter = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(128, sql, "select rxcounter, txcounter from interface where id=%" PRId64 "", (int64_t)ifaceid);

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface counters from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}
	if (sqlite3_column_count(sqlstmt) != 2) {
		sqlite3_finalize(sqlstmt);
		return 0;
	}
	if (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		*rxcounter = (uint64_t)sqlite3_column_int64(sqlstmt, 0);
		*txcounter = (uint64_t)sqlite3_column_int64(sqlstmt, 1);
	}
	sqlite3_finalize(sqlstmt);

	return 1;
}

int db_getinterfaceinfo(const char *iface, interfaceinfo *info)
{
	int rc;
	char sql[SQLBUFLEN], *ifaceidin = NULL;
	sqlite3_int64 ifaceid;
	sqlite3_stmt *sqlstmt;

	if (!isifacemergeparam(iface)) {
		ifaceid = db_getinterfaceid(iface, 0);
		if (ifaceid == 0) {
			return 0;
		}
		sqlite3_snprintf(SQLBUFLEN, sql, "select name, alias, active, strftime('%%s', created%s), strftime('%%s', updated%s), rxcounter, txcounter, rxtotal, txtotal from interface where id=%" PRId64 "", db_get_unixtime_modifier(), db_get_unixtime_modifier(), (int64_t)ifaceid);
	} else {
		ifaceidin = db_getinterfaceidin(iface);
		if (ifaceidin == NULL || strlen(ifaceidin) < 1) {
			free(ifaceidin);
			return 0;
		}
		sqlite3_snprintf(SQLBUFLEN, sql, "select '%q', NULL, max(active), max(strftime('%%s', created%s)), min(strftime('%%s', updated%s)), 0, 0, sum(rxtotal), sum(txtotal) from interface where id in (%s)", iface, db_get_unixtime_modifier(), db_get_unixtime_modifier(), ifaceidin);
		free(ifaceidin);
	}

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface information from database (prepare:%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}
	if (sqlite3_column_count(sqlstmt) != 9) {
		return 0;
	}
	rc = sqlite3_step(sqlstmt);
	if (rc != SQLITE_ROW) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface information from database (step:%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		sqlite3_finalize(sqlstmt);
		return 0;
	}
	if (sqlite3_column_text(sqlstmt, 0) != NULL) {
		strncpy_nt(info->name, (const char *)sqlite3_column_text(sqlstmt, 0), MAXIFPARAMLEN);
	} else {
		info->name[0] = '\0';
	}
	if (sqlite3_column_text(sqlstmt, 1) != NULL) {
		strncpy_nt(info->alias, (const char *)sqlite3_column_text(sqlstmt, 1), 32);
	} else {
		info->alias[0] = '\0';
	}
	info->active = sqlite3_column_int(sqlstmt, 2);
	info->created = (time_t)sqlite3_column_int64(sqlstmt, 3);
	info->updated = (time_t)sqlite3_column_int64(sqlstmt, 4);
	info->rxcounter = (uint64_t)sqlite3_column_int64(sqlstmt, 5);
	info->txcounter = (uint64_t)sqlite3_column_int64(sqlstmt, 6);
	info->rxtotal = (uint64_t)sqlite3_column_int64(sqlstmt, 7);
	info->txtotal = (uint64_t)sqlite3_column_int64(sqlstmt, 8);
	sqlite3_finalize(sqlstmt);

	return 1;
}

int db_setalias(const char *iface, const char *alias)
{
	char sql[128];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(128, sql, "update interface set alias='%q' where id=%" PRId64 "", alias, (int64_t)ifaceid);
	return db_exec(sql);
}

int db_setinfo(const char *name, const char *value, const int createifnotfound)
{
	int rc;
	char sql[512];

	sqlite3_snprintf(512, sql, "update info set value='%q' where name='%q'", value, name);
	rc = db_exec(sql);
	if (!rc || (!sqlite3_changes(db) && !createifnotfound)) {
		return 0;
	}
	if (!sqlite3_changes(db) && createifnotfound) {
		sqlite3_snprintf(512, sql, "insert into info (name, value) values ('%q', '%q')", name, value);
		rc = db_exec(sql);
	}
	return rc;
}

char *db_getinfo(const char *name)
{
	int rc;
	char sql[128];
	static char buffer[64];
	sqlite3_stmt *sqlstmt;

	buffer[0] = '\0';

	sqlite3_snprintf(128, sql, "select value from info where name='%q'", name);

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get info value for \"%s\" from database (%d): %s", name, rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return buffer;
	}
	if (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		if (sqlite3_column_text(sqlstmt, 0) != NULL) {
			strncpy_nt(buffer, (const char *)sqlite3_column_text(sqlstmt, 0), 64);
		}
	}
	sqlite3_finalize(sqlstmt);

	return buffer;
}

int db_getiflist(iflist **ifl)
{
	return db_getiflist_sorted(ifl, 0);
}

int db_getiflist_sorted(iflist **ifl, const int orderbytraffic)
{
	int rc;
	const char *constsql;
	sqlite3_stmt *sqlstmt;

	if (!orderbytraffic) {
		if (cfg.interfaceorder == 1) {
			constsql = "select name, id from interface order by alias asc, name asc";
		} else {
			constsql = "select name, id from interface order by name asc";
		}
	} else {
		constsql = "select name, id from interface order by rxtotal+txtotal desc";
	}

	if (debug > 1) {
		printf("sql: %s\n", constsql);
	}

	rc = sqlite3_prepare_v2(db, constsql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface list from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return -1;
	}

	rc = 0;
	while (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		if (sqlite3_column_text(sqlstmt, 0) == NULL) {
			continue;
		}
		if (!iflistadd(ifl, (const char *)sqlite3_column_text(sqlstmt, 0), (int64_t)sqlite3_column_int64(sqlstmt, 1), 0)) {
			break;
		}
		rc++;
	}

	sqlite3_finalize(sqlstmt);

	return rc;
}

char *db_get_date_generator(const int range, const short direct, const char *nowdate)
{
	static char dgen[512];
	dgen[0] = '\0';

	switch (range) {
		case 0: /* 5min */
			snprintf(dgen, 512, "datetime(%s, ('-' || (strftime('%%M', %s)) || ' minutes'), ('-' || (strftime('%%S', %s)) || ' seconds'), ('+' || (round(strftime('%%M', %s)/5,0)*5) || ' minutes')%s)", nowdate, nowdate, nowdate, nowdate, cfg.dbtzmodifier);
			break;
		case 1: /* hour */
			snprintf(dgen, 512, "strftime('%%Y-%%m-%%d %%H:00:00', %s%s)", nowdate, cfg.dbtzmodifier);
			break;
		case 2: /* day */
		case 5: /* top */
			snprintf(dgen, 512, "date(%s%s)", nowdate, cfg.dbtzmodifier);
			break;
		case 3: /* month */
			if (direct || cfg.monthrotate == 1) {
				snprintf(dgen, 512, "strftime('%%Y-%%m-01', %s%s)", nowdate, cfg.dbtzmodifier);
			} else {
				snprintf(dgen, 512, "strftime('%%Y-%%m-01', %s%s, '-%d days')", nowdate, cfg.dbtzmodifier, cfg.monthrotate - 1);
			}
			break;
		case 4: /* year */
			if (direct || cfg.monthrotate == 1 || cfg.monthrotateyears == 0) {
				snprintf(dgen, 512, "strftime('%%Y-01-01', %s%s)", nowdate, cfg.dbtzmodifier);
			} else {
				snprintf(dgen, 512, "strftime('%%Y-01-01', %s%s, '-%d days')", nowdate, cfg.dbtzmodifier, cfg.monthrotate - 1);
			}
			break;
		default:
			break;
	}
	return dgen;
}

int db_addtraffic(const char *iface, const uint64_t rx, const uint64_t tx)
{
	return db_addtraffic_dated(iface, rx, tx, 0);
}

int db_addtraffic_dated(const char *iface, const uint64_t rx, const uint64_t tx, const uint64_t timestamp)
{
	int i, intransaction = db_intransaction;
	char sql[1024], nowdate[64];
	sqlite3_int64 ifaceid = 0;

	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year", "top"};
	const int32_t *featurecfg[] = {&cfg.fiveminutehours, &cfg.hourlydays, &cfg.dailydays, &cfg.monthlymonths, &cfg.yearlyyears, &cfg.topdayentries};

	ifaceid = db_getinterfaceid(iface, 1);
	if (ifaceid == 0) {
		return 0;
	}

	if (timestamp > 0) {
		snprintf(nowdate, 64, "datetime(%" PRIu64 ", 'unixepoch')", timestamp);
	} else {
		snprintf(nowdate, 64, "'now'");
	}

	if (debug)
		printf("db add %s (%" PRId64 ") %" PRIu64 ": rx %" PRIu64 " - tx %" PRIu64 "\n", iface, (int64_t)ifaceid, timestamp, rx, tx);

	if (!intransaction) {
		if (!db_begintransaction()) {
			return 0;
		}
	}

	/* total */
	if (rx > 0 || tx > 0) {
		sqlite3_snprintf(1024, sql, "update interface set rxtotal=rxtotal+%" PRIu64 ", txtotal=txtotal+%" PRIu64 " where id=%" PRId64 "", rx, tx, (int64_t)ifaceid);
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	/* time specific */
	for (i = 0; i < 6; i++) {
		if (*featurecfg[i] == 0) {
			continue;
		}
		sqlite3_snprintf(1024, sql, "insert or ignore into %s (interface, date, rx, tx) values (%" PRId64 ", %s, 0, 0)", datatables[i], (int64_t)ifaceid, db_get_date_generator(i, 0, nowdate));
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
		sqlite3_snprintf(1024, sql, "update %s set rx=rx+%" PRIu64 ", tx=tx+%" PRIu64 " where interface=%" PRId64 " and date=%s", datatables[i], rx, tx, (int64_t)ifaceid, db_get_date_generator(i, 0, nowdate));
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (!intransaction) {
		return db_committransaction();
	}
	return 1;
}

int db_setcreation(const char *iface, const time_t timestamp)
{
	char sql[256];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(256, sql, "update interface set created=datetime(%" PRIu64 ", 'unixepoch'%s) where id=%" PRId64 "", (uint64_t)timestamp, cfg.dbtzmodifier, (int64_t)ifaceid);
	return db_exec(sql);
}

int db_settotal(const char *iface, const uint64_t rx, const uint64_t tx)
{
	char sql[256];
	sqlite3_int64 ifaceid = 0;

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	sqlite3_snprintf(256, sql, "update interface set rxtotal=%" PRIu64 ", txtotal=%" PRIu64 " where id=%" PRId64 "", rx, tx, (int64_t)ifaceid);
	return db_exec(sql);
}

/* used only for legacy data import */
int db_insertdata(const char *table, const char *iface, const uint64_t rx, const uint64_t tx, const uint64_t timestamp)
{
	int i, index = -1;
	char sql[1024], nowdate[64];
	sqlite3_int64 ifaceid = 0;

	const char *datatables[] = {"hour", "day", "month", "year", "top"};

	for (i = 0; i < 5; i++) {
		if (strcmp(table, datatables[i]) == 0) {
			index = i;
			break;
		}
	}

	if (index == -1) {
		return 0;
	}

	ifaceid = db_getinterfaceid(iface, 0);
	if (ifaceid == 0) {
		return 0;
	}

	/* legacy data is always local timezone; keep calendar tables on local dates,
	 * but store hour rows as UTC when UseUTC is enabled */
	if (cfg.useutc && index > 0) {
		snprintf(nowdate, 64, "datetime(%" PRIu64 ", 'unixepoch', 'localtime')", timestamp);
	} else {
		snprintf(nowdate, 64, "datetime(%" PRIu64 ", 'unixepoch')", timestamp);
	}

	sqlite3_snprintf(1024, sql, "insert or ignore into %s (interface, date, rx, tx) values (%" PRId64 ", %s, %" PRIu64 ", %" PRIu64 ")", table, (int64_t)ifaceid, db_get_date_generator(index + 1, 1, nowdate), rx, tx);
	return db_exec(sql);
}

int db_removeoldentries(void)
{
	int rc, i;
	char sql[256];
	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year"};
	const int32_t entrylimits[] = {cfg.fiveminutehours * 12, cfg.hourlydays * 24, cfg.dailydays, cfg.monthlymonths, cfg.yearlyyears};
	iflist *dbifl = NULL, *dbifl_i = NULL;

	if (debug) {
		timeused_debug(__func__, 1);
		printf("db: removing old entries\n");
	}

	if (db_getiflist(&dbifl) <= 0) {
		return 0;
	} else {
		dbifl_i = dbifl;
	}

	if (!db_begintransaction()) {
		iflistfree(&dbifl);
		return 0;
	}

	while (dbifl_i != NULL) {
		if (debug) {
			printf("%s, id %" PRId64 "\n", dbifl_i->interface, dbifl_i->id);
		}
		if (cfg.topdayentries > 0) {
			if (debug) {
				printf("  top - %d entries to be left\n", cfg.topdayentries);
			}
			sqlite3_snprintf(256, sql, "delete from top where id in ( select id from top where interface=%" PRId64 " and date!=date('now'%s) order by rx+tx desc, date asc limit -1 offset %d )", dbifl_i->id, cfg.dbtzmodifier, cfg.topdayentries);
			if (!db_exec(sql)) {
				db_rollbacktransaction();
				iflistfree(&dbifl);
				return 0;
			}
		} else if (debug) {
			printf("  top - disabled (%d), skipping\n", cfg.topdayentries);
		}
		for (i = 0; i < 5; i++) {
			if (entrylimits[i] <= 0) {
				if (debug) {
					printf("  %s - disabled (%d), skipping\n", datatables[i], entrylimits[i]);
				}
				continue;
			}
			if (debug) {
				printf("  %s - %d entries to be left\n", datatables[i], entrylimits[i]);
			}
			sqlite3_snprintf(256, sql, "delete from %s where id in ( select id from %s where interface=%" PRId64 " order by date desc limit -1 offset %d )", datatables[i], datatables[i], dbifl_i->id, entrylimits[i]);
			if (!db_exec(sql)) {
				db_rollbacktransaction();
				iflistfree(&dbifl);
				return 0;
			}
		}
		dbifl_i = dbifl_i->next;
	}

	iflistfree(&dbifl);

	rc = db_committransaction();
	timeused_debug(__func__, 0);
	return rc;
}

int db_removedisabledresolutionentries(void)
{
	int rc;
	char sql[256];

	timeused_debug(__func__, 1);

	if (cfg.topdayentries != 0 && cfg.fiveminutehours != 0 && cfg.hourlydays != 0 && cfg.dailydays != 0 && cfg.monthlymonths != 0 && cfg.yearlyyears != 0) {
		if (debug) {
			printf("db: all entry resolutions are enabled, no removal needed\n");
		}
		return 1;
	}

	if (!db_begintransaction()) {
		return 0;
	}

	if (cfg.topdayentries == 0) {
		if (debug) {
			printf("db: top removal\n");
		}
		sqlite3_snprintf(256, sql, "delete from top");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (cfg.fiveminutehours == 0) {
		if (debug) {
			printf("db: fiveminute removal\n");
		}
		sqlite3_snprintf(256, sql, "delete from fiveminute");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (cfg.hourlydays == 0) {
		if (debug) {
			printf("db: hour removal\n");
		}
		sqlite3_snprintf(256, sql, "delete from hour");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (cfg.dailydays == 0) {
		if (debug) {
			printf("db: day removal");
		}
		sqlite3_snprintf(256, sql, "delete from day");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (cfg.monthlymonths == 0) {
		if (debug) {
			printf("db: month removal");
		}
		sqlite3_snprintf(256, sql, "delete from month");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	if (cfg.yearlyyears == 0) {
		if (debug) {
			printf("db: year removal");
		}
		sqlite3_snprintf(256, sql, "delete from year");
		if (!db_exec(sql)) {
			db_rollbacktransaction();
			return 0;
		}
	}

	rc = db_committransaction();

	timeused_debug(__func__, 0);

	return rc;
}

int db_vacuum(void)
{
	int rc;

	timeused_debug(__func__, 1);

	if (debug) {
		printf("db: vacuum\n");
	}

	rc = db_exec("VACUUM");

	timeused_debug(__func__, 0);

	return rc;
}

int db_begintransaction(void)
{
	int rc;

	if (debug) {
		printf("db: begin transaction\n");
	}

	rc = sqlite3_exec(db, "BEGIN IMMEDIATE", 0, 0, 0);
	if (rc) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Begin transaction to database failed (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}
	db_intransaction = 1;
	return 1;
}

int db_committransaction(void)
{
	int rc;

	if (debug) {
		printf("db: commit transaction\n");
	}

	db_intransaction = 0;

	rc = sqlite3_exec(db, "COMMIT", 0, 0, 0);
	if (rc) {
		snprintf(errorstring, 1024, "Commit transaction to database failed (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		/* execute rollback if commit failure left the transaction open */
		if (!sqlite3_get_autocommit(db)) {
			db_rollbacktransaction();
		}
		db_errcode = rc;
		return 0;
	}
	return 1;
}

int db_rollbacktransaction(void)
{
	int rc;

	if (debug) {
		printf("db: rollback transaction\n");
	}

	db_intransaction = 0;

	rc = sqlite3_exec(db, "ROLLBACK", 0, 0, 0);
	if (rc) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Transaction rollback failed (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return 0;
	}
	return 1;
}

int db_iserrcodefatal(int errcode)
{
	switch (errcode) {
		case SQLITE_OK:
		case SQLITE_FULL:
		case SQLITE_IOERR:
		case SQLITE_LOCKED:
		case SQLITE_BUSY:
			return 0;
		default:
			return 1;
	}
}

int db_isdiskfull(int errcode)
{
	if (errcode == SQLITE_FULL) {
		return 1;
	} else {
		return 0;
	}
}

#if HAVE_DECL_SQLITE_CHECKPOINT_RESTART
void db_walcheckpoint(void)
{
	double used_secs = 0.0;

	timeused(__func__, 1);
#if HAVE_DECL_SQLITE_CHECKPOINT_TRUNCATE
	sqlite3_wal_checkpoint_v2(db, NULL, SQLITE_CHECKPOINT_TRUNCATE, NULL, NULL);
#else
	sqlite3_wal_checkpoint_v2(db, NULL, SQLITE_CHECKPOINT_RESTART, NULL, NULL);
#endif
	timeused(__func__, 0);

	used_secs = timeused(__func__, 0);
	if (used_secs > SLOWDBWARNLIMIT) {
		snprintf(errorstring, 1024, "Write-Ahead Logging checkpoint took %.1f seconds.", used_secs);
		printe(PT_Warning);
	}
}
#endif

int db_getdata(dbdatalist **dbdata, dbdatalistinfo *listinfo, const char *iface, const char *table, const uint32_t resultlimit)
{
	return db_getdata_range(dbdata, listinfo, iface, table, resultlimit, "", "");
}

int db_getdata_range(dbdatalist **dbdata, dbdatalistinfo *listinfo, const char *iface, const char *table, const uint32_t resultlimit, const char *databegin, const char *dataend)
{
	int ret, i, rc;
	const char *datatables[] = {"fiveminute", "hour", "day", "month", "year", "top", "percentile"};
	char sql[SQLBUFLEN], limit[64], dbegin[38], dend[45], *ifaceidin = NULL;
	sqlite3_stmt *sqlstmt;
	time_t timestamp;
	int64_t rowid;
	uint64_t rx, tx;

	listinfo->count = 0;

	ret = 0;
	for (i = 0; i < 7; i++) {
		if (strcmp(table, datatables[i]) == 0) {
			ret = 1;
			break;
		}
	}
	if (!ret) {
		return 0;
	}

	ifaceidin = db_getinterfaceidin(iface);
	if (ifaceidin == NULL) {
		return 0;
	}

	dbegin[0] = '\0';
	if (strlen(databegin)) {
		if (strcmp(databegin, "today") == 0) {
			snprintf(dbegin, 38, " and date >= date('now'%s)", cfg.dbtzmodifier);
		} else {
			snprintf(dbegin, 38, " and date >= '%s'", databegin);
		}
	}

	dend[0] = '\0';
	if (strlen(dataend)) {
		if (strchr(dataend, ':')) {
			snprintf(dend, 45, " and date <= datetime('%s')", dataend);
		} else {
			snprintf(dend, 45, " and date <= datetime('%s 23:59:59')", dataend);
		}
	}

	limit[0] = '\0';
	if (resultlimit > 0 && (!strlen(dbegin) || !strlen(dend))) {
		snprintf(limit, 64, "limit %" PRIu32 "", resultlimit);
	}

	/* note that using the linked list reverses the order */
	/* most recent last in the linked list is considered the normal order */
	if (strcmp(table, "top") == 0) {
		/* 'top' entries, requires different query due to rx+tx ordering */
		if (strlen(dbegin)) {
			if (resultlimit > 0) {
				snprintf(limit, 64, "limit %" PRIu32 "", resultlimit);
			}
			sqlite3_snprintf(SQLBUFLEN, sql, "select * from (select id, strftime('%%s', date%s) as unixdate, sum(rx) as sumrx, sum(tx) as sumtx, date from day where interface in (%s)%s%s group by date order by sumrx+sumtx desc, date asc %s) order by sumrx+sumtx asc, date desc", db_get_unixtime_modifier(), ifaceidin, dbegin, dend, limit);
		} else {
			sqlite3_snprintf(SQLBUFLEN, sql, "select * from (select id, strftime('%%s', date%s) as unixdate, sum(rx) as sumrx, sum(tx) as sumtx, date from top where interface in (%s) group by date order by sumrx+sumtx desc, date asc %s) order by sumrx+sumtx asc, date desc", db_get_unixtime_modifier(), ifaceidin, limit);
		}
	} else if (strcmp(table, "percentile") == 0) {
		/* 'percentile' is a meta table collected from 'fiveminute' grouped as hours requiring as different query */
		/* group by the stored local/UTC hour so half-hour offsets stay in one bucket,
		 * and return timestamps at the start of that hour for graph alignment */
		if (strlen(dbegin) && strlen(limit)) {
			sqlite3_snprintf(SQLBUFLEN, sql, "select * from (select id, strftime('%%s', strftime('%%Y-%%m-%%d %%H:00:00', date)%s) as unixdate, sum(rx), sum(tx), date from fiveminute where interface in (%s)%s%s group by strftime('%%Y-%%m-%%d %%H', date) order by date asc %s) order by date desc", db_get_unixtime_modifier(), ifaceidin, dbegin, dend, limit);
		} else {
			sqlite3_snprintf(SQLBUFLEN, sql, "select id, strftime('%%s', strftime('%%Y-%%m-%%d %%H:00:00', date)%s) as unixdate, sum(rx), sum(tx) from fiveminute where interface in (%s)%s%s group by strftime('%%Y-%%m-%%d %%H', date) order by date desc %s", db_get_unixtime_modifier(), ifaceidin, dbegin, dend, limit);
		}
	} else {
		if (strlen(dbegin) && strlen(limit)) {
			sqlite3_snprintf(SQLBUFLEN, sql, "select * from (select id, strftime('%%s', date%s) as unixdate, sum(rx), sum(tx), date from %s where interface in (%s)%s%s group by date order by date asc %s) order by date desc", db_get_unixtime_modifier(), table, ifaceidin, dbegin, dend, limit);
		} else {
			sqlite3_snprintf(SQLBUFLEN, sql, "select id, strftime('%%s', date%s) as unixdate, sum(rx), sum(tx) from %s where interface in (%s)%s%s group by date order by date desc %s", db_get_unixtime_modifier(), table, ifaceidin, dbegin, dend, limit);
		}
	}
	free(ifaceidin);

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Get data prepare failed (%d: %s): \"%.*s\"", rc, sqlite3_errmsg(db), SQLERRLEN, sql);
		printe(PT_Error);
		return 0;
	}

	rc = sqlite3_column_count(sqlstmt);
	if (rc < 4) {
		snprintf(errorstring, 1024, "Get data returned unexpected column count %d instead of at least 4: \"%.*s\"", rc, SQLERRLEN, sql);
		printe(PT_Error);
		sqlite3_finalize(sqlstmt);
		return 0;
	}

	while (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		rowid = (int64_t)sqlite3_column_int64(sqlstmt, 0);
		timestamp = (time_t)sqlite3_column_int64(sqlstmt, 1);
		rx = (uint64_t)sqlite3_column_int64(sqlstmt, 2);
		tx = (uint64_t)sqlite3_column_int64(sqlstmt, 3);
		if (!dbdatalistadd(dbdata, rx, tx, timestamp, rowid)) {
			snprintf(errorstring, 1024, "Storing data for processing failed: %s", strerror(errno));
			printe(PT_Error);
			ret = 0;
			break;
		}
		updatelistinfo(listinfo, rx, tx, timestamp);
	}
	sqlite3_finalize(sqlstmt);

	/* clean list on failure */
	if (!ret) {
		dbdatalistfree(dbdata);
		listinfo->count = 0;
	}

	return ret;
}

void updatelistinfo(dbdatalistinfo *listinfo, const uint64_t rx, const uint64_t tx, const time_t timestamp)
{
	if (listinfo->count == 0) {
		listinfo->maxtime = timestamp;
		listinfo->mintime = timestamp;
		listinfo->maxrx = rx;
		listinfo->minrx = rx;
		listinfo->maxtx = tx;
		listinfo->mintx = tx;
		listinfo->min = rx + tx;
		listinfo->max = rx + tx;
		listinfo->sumrx = rx;
		listinfo->sumtx = tx;
	} else {
		if (timestamp > listinfo->maxtime) {
			listinfo->maxtime = timestamp;
		}
		if (timestamp < listinfo->mintime) {
			listinfo->mintime = timestamp;
		}
		if (rx < listinfo->minrx) {
			listinfo->minrx = rx;
		}
		if (tx < listinfo->mintx) {
			listinfo->mintx = tx;
		}
		if (rx > listinfo->maxrx) {
			listinfo->maxrx = rx;
		}
		if (tx > listinfo->maxtx) {
			listinfo->maxtx = tx;
		}
		if (rx + tx > listinfo->max) {
			listinfo->max = rx + tx;
		}
		if (rx + tx < listinfo->min) {
			listinfo->min = rx + tx;
		}
		listinfo->sumrx += rx;
		listinfo->sumtx += tx;
	}
	listinfo->count++;
}

int dbdatalistadd(dbdatalist **dbdata, const uint64_t rx, const uint64_t tx, const time_t timestamp, const int64_t rowid)
{
	dbdatalist *newdata;

	newdata = malloc(sizeof(dbdatalist));
	if (newdata == NULL) {
		return 0;
	}

	newdata->next = *dbdata;
	*dbdata = newdata;

	newdata->rowid = rowid;
	newdata->timestamp = timestamp;
	newdata->rx = rx;
	newdata->tx = tx;

	return 1;
}

void dbdatalistfree(dbdatalist **dbdata)
{
	dbdatalist *dbdata_prev;

	while (*dbdata != NULL) {
		dbdata_prev = *dbdata;
		*dbdata = (*dbdata)->next;
		free(dbdata_prev);
	}
}

int isifacemergeparam(const char *input)
{
	if (input == NULL || input[0] == '\0') {
		return 0;
	}

	return strchr(input, '+') != NULL || strchr(input, '*') != NULL || strchr(input, '%') != NULL;
}

static int queryinterfacepartisvalid(const char *part, const unsigned int len)
{
	unsigned int i;

	if (len == 0) {
		return 0;
	}

	for (i = 0; i < len; i++) {
		if (part[i] == '*' || part[i] == '%') {
			if (len < 2 || i != len - 1) {
				return 0;
			}
		}
	}

	return 1;
}

static int ifacepartmatches(const char *name, const char *part, const unsigned int partlen)
{
	size_t namelen;

	namelen = strlen(name);
	if (partlen >= 2 && (part[partlen - 1] == '*' || part[partlen - 1] == '%')) {
		if (namelen < (size_t)partlen - 1) {
			return 0;
		}
		return strncmp(name, part, partlen - 1) == 0;
	}

	if (namelen != (size_t)partlen) {
		return 0;
	}
	return memcmp(name, part, partlen) == 0;
}

static size_t matchedidlistlength(iflist *matched)
{
	iflist *item;
	char idbuf[32];
	size_t len = 0;

	for (item = matched; item != NULL; item = item->next) {
		if (len > 0) {
			len++;
		}
		len += (size_t)snprintf(idbuf, sizeof(idbuf), "%" PRId64, (int64_t)item->id);
	}

	return len;
}

static char *matchedidlist(iflist *matched)
{
	iflist *item;
	char *result;
	size_t len, pos;

	len = matchedidlistlength(matched);
	if (len == 0 || len > MERGEDIDLISTMAX) {
		return NULL;
	}

	result = malloc(len + 1);
	if (result == NULL) {
		panicexit(__FILE__, __LINE__);
	}

	pos = 0;
	for (item = matched; item != NULL; item = item->next) {
		if (pos > 0) {
			result[pos++] = ',';
		}
		pos += (size_t)snprintf(result + pos, len + 1 - pos, "%" PRId64, (int64_t)item->id);
	}
	result[pos] = '\0';

	return result;
}

static int partiswildcard(const char *part, const unsigned int partlen)
{
	return partlen >= 2 && (part[partlen - 1] == '*' || part[partlen - 1] == '%');
}

/* ascii case fold matches SQLite nocase, which does not follow the process locale */
static int asciiprefixmatch(const char *text, const char *prefix, const size_t prefixlen, const int casesensitive)
{
	size_t i;
	unsigned char tc, pc;

	if (strlen(text) < prefixlen) {
		return 0;
	}

	for (i = 0; i < prefixlen; i++) {
		tc = (unsigned char)text[i];
		pc = (unsigned char)prefix[i];
		if (!casesensitive) {
			if (tc >= 'A' && tc <= 'Z') {
				tc = (unsigned char)(tc + ('a' - 'A'));
			}
			if (pc >= 'A' && pc <= 'Z') {
				pc = (unsigned char)(pc + ('a' - 'A'));
			}
		}
		if (tc != pc) {
			return 0;
		}
	}

	return 1;
}

static int aliaswildcardmatches(const char *alias, const char *part, const unsigned int prefixlen)
{
	if (cfg.ifacematchmethod < 1 || alias == NULL || alias[0] == '\0' || prefixlen == 0) {
		return 0;
	}

	return asciiprefixmatch(alias, part, prefixlen, cfg.ifacematchmethod == 1);
}

static int resolvealiaspart(const char *part, const unsigned int partlen, char *name)
{
	char alias[MAXIFPARAMLEN];
	int method;

	name[0] = '\0';
	if (cfg.ifacematchmethod < 1 || partlen == 0 || partlen >= MAXIFPARAMLEN) {
		return 0;
	}

	memcpy(alias, part, partlen);
	alias[partlen] = '\0';

	for (method = 1; method <= cfg.ifacematchmethod; method++) {
		if (db_setinterfacebyalias(name, alias, method)) {
			return 1;
		}
	}

	return 0;
}

typedef struct mergeif {
	char name[MAXIFLEN];
	char alias[32];
	int64_t id;
	struct mergeif *next;
} mergeif;

static void mergeiffree(mergeif **list)
{
	mergeif *prev;

	while (*list != NULL) {
		prev = *list;
		*list = (*list)->next;
		free(prev);
	}
}

static int mergeifadd(mergeif **list, const char *name, const char *alias, const int64_t id)
{
	mergeif *newif, *iter;

	newif = malloc(sizeof(mergeif));
	if (newif == NULL) {
		return 0;
	}

	newif->next = NULL;
	strncpy_nt(newif->name, name, MAXIFLEN);
	if (alias == NULL) {
		newif->alias[0] = '\0';
	} else {
		strncpy_nt(newif->alias, alias, 32);
	}
	newif->id = id;

	if (*list == NULL) {
		*list = newif;
		return 1;
	}

	iter = *list;
	while (iter->next != NULL) {
		iter = iter->next;
	}
	iter->next = newif;

	return 1;
}

static mergeif *mergeiffind(mergeif *list, const char *name)
{
	while (list != NULL) {
		if (strcmp(list->name, name) == 0) {
			return list;
		}
		list = list->next;
	}

	return NULL;
}

/* same order as db_getiflist() so name-only wildcard id lists stay stable */
static int mergeifload(mergeif **list)
{
	int rc;
	const char *sql;
	sqlite3_stmt *sqlstmt;

	*list = NULL;
	if (cfg.interfaceorder == 1) {
		sql = "select name, id, alias from interface order by alias asc, name asc";
	} else {
		sql = "select name, id, alias from interface order by name asc";
	}

	if (debug > 1) {
		printf("sql: %s\n", sql);
	}

	rc = sqlite3_prepare_v2(db, sql, -1, &sqlstmt, NULL);
	if (rc != SQLITE_OK) {
		db_errcode = rc;
		snprintf(errorstring, 1024, "Failed to get interface list from database (%d): %s", rc, sqlite3_errmsg(db));
		printe(PT_Error);
		return -1;
	}

	rc = 0;
	while (sqlite3_step(sqlstmt) == SQLITE_ROW) {
		if (sqlite3_column_text(sqlstmt, 0) == NULL) {
			continue;
		}
		if (!mergeifadd(list, (const char *)sqlite3_column_text(sqlstmt, 0), (const char *)sqlite3_column_text(sqlstmt, 2), (int64_t)sqlite3_column_int64(sqlstmt, 1))) {
			mergeiffree(list);
			rc = -1;
			break;
		}
		rc++;
	}
	sqlite3_finalize(sqlstmt);

	return rc;
}

static int addmergeiface(iflist **matched, const char *name, const int64_t id)
{
	if (iflistsearch(matched, name)) {
		return -1;
	}
	if (!iflistadd(matched, name, id, 0)) {
		return 0;
	}

	return 1;
}

static int resolvefail(mergeif **dbifl, iflist **matched)
{
	mergeiffree(dbifl);
	iflistfree(matched);
	return 0;
}

static unsigned int idlistcount(const char *ids)
{
	unsigned int count;
	const char *p;

	if (ids == NULL || ids[0] == '\0') {
		return 0;
	}

	count = 1;
	for (p = ids; *p != '\0'; p++) {
		if (*p == ',') {
			count++;
		}
	}

	return count;
}

static int idlistcontains(const char *ids, const int64_t id)
{
	char token[32];
	const char *p;
	size_t tokenlen;

	if (ids == NULL || ids[0] == '\0') {
		return 0;
	}

	snprintf(token, sizeof(token), "%" PRId64, id);
	tokenlen = strlen(token);
	p = ids;
	while (*p != '\0') {
		if (strncmp(p, token, tokenlen) == 0 && (p[tokenlen] == '\0' || p[tokenlen] == ',')) {
			return 1;
		}
		p = strchr(p, ',');
		if (p == NULL) {
			break;
		}
		p++;
	}

	return 0;
}

static char *appendunresolvedaliasids(const char *input, char *ids)
{
	const char *part, *plus;
	unsigned int partlen;
	char partbuf[MAXIFPARAMLEN], resolved[MAXIFLEN], idbuf[32], *expanded;
	sqlite3_int64 ifaceid;
	size_t idslen, addlen;

	part = input;
	while (part != NULL && part[0] != '\0') {
		plus = strchr(part, '+');
		if (plus == NULL) {
			partlen = (unsigned int)strlen(part);
		} else {
			partlen = (unsigned int)(plus - part);
		}

		if (partlen > 0 && partlen < MAXIFPARAMLEN) {
			memcpy(partbuf, part, partlen);
			partbuf[partlen] = '\0';
			if (db_getinterfaceid(partbuf, 0) == 0 && resolvealiaspart(part, partlen, resolved)) {
				ifaceid = db_getinterfaceid(resolved, 0);
				if (ifaceid != 0 && !idlistcontains(ids, (int64_t)ifaceid)) {
					snprintf(idbuf, sizeof(idbuf), "%" PRId64, (int64_t)ifaceid);
					addlen = strlen(idbuf);
					idslen = ids == NULL ? 0 : strlen(ids);
					expanded = realloc(ids, idslen + (idslen > 0 ? 1 : 0) + addlen + 1);
					if (expanded == NULL) {
						free(ids);
						panicexit(__FILE__, __LINE__);
					}
					ids = expanded;
					if (idslen > 0) {
						ids[idslen] = ',';
						memcpy(ids + idslen + 1, idbuf, addlen + 1);
					} else {
						memcpy(ids, idbuf, addlen + 1);
					}
				}
			}
		}

		if (plus == NULL) {
			break;
		}
		part = plus + 1;
	}

	return ids;
}

/* match a merge expression against database interfaces. a part is an exact */
/* name, an alias selected with InterfaceMatchMethod, or a prefix with a */
/* trailing * or % wildcard. wildcards match names and, when alias matching */
/* is enabled, alias prefixes. */
static int resolveifacemerge(const char *input, iflist **matched)
{
	mergeif *dbifl = NULL, *dbifl_i;
	iflist *matched_i;
	const char *part, *plus;
	unsigned int partlen, partmatches;
	int wildcard, added, matchedpart;
	char resolved[MAXIFLEN];

	*matched = NULL;

	if (getqueryinterfacecount(input) == 0) {
		return 0;
	}

	if (mergeifload(&dbifl) <= 0) {
		mergeiffree(&dbifl);
		return 0;
	}

	part = input;
	while (part != NULL && part[0] != '\0') {
		plus = strchr(part, '+');
		if (plus == NULL) {
			partlen = (unsigned int)strlen(part);
		} else {
			partlen = (unsigned int)(plus - part);
		}

		partmatches = 0;
		wildcard = partiswildcard(part, partlen);
		dbifl_i = dbifl;
		while (dbifl_i != NULL) {
			matchedpart = ifacepartmatches(dbifl_i->name, part, partlen);
			if (!matchedpart && wildcard) {
				matchedpart = aliaswildcardmatches(dbifl_i->alias, part, partlen - 1);
			}
			if (matchedpart) {
				added = addmergeiface(matched, dbifl_i->name, dbifl_i->id);
				if (added <= 0) {
					return resolvefail(&dbifl, matched);
				}
				partmatches++;
			}
			dbifl_i = dbifl_i->next;
		}

		if (partmatches == 0 && !wildcard && resolvealiaspart(part, partlen, resolved)) {
			dbifl_i = mergeiffind(dbifl, resolved);
			if (dbifl_i != NULL) {
				added = addmergeiface(matched, dbifl_i->name, dbifl_i->id);
				if (added <= 0) {
					return resolvefail(&dbifl, matched);
				}
				partmatches++;
			}
		}

		if (partmatches == 0) {
			return resolvefail(&dbifl, matched);
		}

		if (plus == NULL) {
			break;
		}
		part = plus + 1;
	}

	mergeiffree(&dbifl);

	if (*matched == NULL || matchedidlistlength(*matched) > MERGEDIDLISTMAX) {
		iflistfree(matched);
		return 0;
	}

	partmatches = 0;
	matched_i = *matched;
	while (matched_i != NULL) {
		partmatches++;
		matched_i = matched_i->next;
	}

	return (int)partmatches;
}

unsigned int getqueryinterfacecount(const char *input)
{
	unsigned int i, len, partstart, ifacecount = 1;

	if (input == NULL) {
		return 0;
	}

	len = (unsigned int)strlen(input);
	if (!len || input[0] == '+' || input[len - 1] == '+') {
		return 0;
	}

	partstart = 0;
	for (i = 0; i < len; i++) {
		if (input[i] == '\'' || input[i] == '"' || input[i] == '<' || input[i] == '>' || input[i] == ';' || input[i] == '\\') {
			return 0;
		}
		if (input[i] == '+') {
			if (i > 0 && input[i - 1] == '+') {
				return 0;
			}
			if (!queryinterfacepartisvalid(input + partstart, i - partstart)) {
				return 0;
			}
			ifacecount++;
			partstart = i + 1;
		}
	}

	if (!queryinterfacepartisvalid(input + partstart, len - partstart)) {
		return 0;
	}

	return ifacecount;
}

char *getifaceinquery(const char *input)
{
	unsigned int i, j, ifacecount;
	char *result;

	ifacecount = getqueryinterfacecount(input);

	if (ifacecount == 0 || strchr(input, '*') != NULL || strchr(input, '%') != NULL) {
		return NULL;
	}

	/* each interface requires two quotes and comma or \0 so 3 extra chars */
	j = (unsigned int)strlen(input) + ifacecount * 3;
	result = malloc(sizeof(char) * j);
	if (result == NULL) {
		panicexit(__FILE__, __LINE__);
	}

	memset(result, '\0', j);

	result[0] = '\'';
	j = 1;
	for (i = 0; i < (unsigned int)strlen(input); i++) {
		if (input[i] == '+') {
			strcat(result, "','");
			j += 3;
		} else {
			result[j] = input[i];
			j++;
		}
	}
	result[j] = '\'';

	return result;
}
