#ifndef VNSTAT_TESTS_H
#define VNSTAT_TESTS_H

#include <check.h>
#include <stdint.h>

extern int output_suppressed;

Suite *test_suite(void);
void verify_fork_status(void);
void setup(void);
void teardown(void);
void suppress_output(void);
void restore_output(void);
int pipe_output(void);
void disable_logprints(void);
int clean_testdbdir(void);
int create_testdir(void);
int create_directory(const char *directory);
int remove_directory(const char *directory);
int create_zerosize_dbfile(const char *iface);
int check_dbfile_exists(const char *iface, const int minsize);
int fake_proc_net_dev(const char *mode, const char *iface, const int rx, const int tx, const int rxp, const int txp);
int fake_sys_class_net(const char *iface, const int rx, const int tx, const int rxp, const int txp, const int speed);
uint64_t get_timestamp(const int year, const int month, const int day, const int hour, const int minute);

#ifndef TESTDIR
#define TESTDIR "testdir"
#endif

#define TESTDBDIR          TESTDIR"/database"
#define TESTPROCDIR        TESTDIR"/proc"
#define TESTSYSCLASSNETDIR TESTDIR"/sysclassnet"

#if !defined(CFGFILE)
#define CFGFILE            "tests/vnstat.conf"
#endif

#if !defined(__linux__)
#define linuxonly return
#else
#define linuxonly
#endif

#if !defined(__linux__)
#define linuxonly_exit exit(1)
#else
#define linuxonly_exit
#endif

/* Check before 0.9.10 stores integer assertion values in int, which
 * truncates 64-bit values such as traffic counters. */
#if !defined(CHECK_MAJOR_VERSION) || (CHECK_MAJOR_VERSION == 0 && (CHECK_MINOR_VERSION < 9 || (CHECK_MINOR_VERSION == 9 && CHECK_MICRO_VERSION < 10)))
#include <inttypes.h>

#ifdef _ck_assert_int
#undef _ck_assert_int
#endif
#define _ck_assert_int(X, OP, Y) do { \
	intmax_t _ck_x = (X); \
	intmax_t _ck_y = (Y); \
	ck_assert_msg(_ck_x OP _ck_y, "Assertion '%s %s %s' failed: %s==%"PRIdMAX", %s==%"PRIdMAX, #X, #OP, #Y, #X, _ck_x, #Y, _ck_y); \
} while (0)
#endif

/* Check 0.9.8 evaluates assertion macro arguments twice, which breaks
 * expressions with side effects such as waitpid(), sqlite3_step() and
 * functions that append to an output list. Evaluate each argument once. */
#if !defined(CHECK_MAJOR_VERSION) || (CHECK_MAJOR_VERSION == 0 && (CHECK_MINOR_VERSION < 9 || (CHECK_MINOR_VERSION == 9 && CHECK_MICRO_VERSION < 9)))
#include <string.h>

#ifdef ck_assert_int_eq
#undef ck_assert_int_eq
#endif
#define ck_assert_int_eq(X, Y) _ck_assert_int(X, ==, Y)

#ifdef ck_assert_int_ne
#undef ck_assert_int_ne
#endif
#define ck_assert_int_ne(X, Y) _ck_assert_int(X, !=, Y)

#ifdef ck_assert_str_eq
#undef ck_assert_str_eq
#endif
#define ck_assert_str_eq(X, Y) do { \
	const char *_ck_x = (X); \
	const char *_ck_y = (Y); \
	ck_assert_msg(strcmp(_ck_x, _ck_y) == 0, "Assertion '%s == %s' failed: %s==\"%s\", %s==\"%s\"", #X, #Y, #X, _ck_x, #Y, _ck_y); \
} while (0)

#ifdef ck_assert_str_ne
#undef ck_assert_str_ne
#endif
#define ck_assert_str_ne(X, Y) do { \
	const char *_ck_x = (X); \
	const char *_ck_y = (Y); \
	ck_assert_msg(strcmp(_ck_x, _ck_y) != 0, "Assertion '%s != %s' failed: %s==\"%s\", %s==\"%s\"", #X, #Y, #X, _ck_x, #Y, _ck_y); \
} while (0)
#endif

/* for compatibility with older check framework versions */
#ifndef ck_assert_int_ge
#define ck_assert_int_ge(X, Y) _ck_assert_int(X, >=, Y)
#endif

#ifndef ck_assert_int_gt
#define ck_assert_int_gt(X, Y) _ck_assert_int(X, >, Y)
#endif

#ifndef ck_assert_int_le
#define ck_assert_int_le(X, Y) _ck_assert_int(X, <=, Y)
#endif

#ifndef ck_assert_int_lt
#define ck_assert_int_lt(X, Y) _ck_assert_int(X, <, Y)
#endif

#ifndef _ck_assert_ptr
#define _ck_assert_ptr(X, OP, Y) do { \
  const void *_ck_x = (X); \
  const void *_ck_y = (Y); \
  ck_assert_msg(_ck_x OP _ck_y, "Assertion '%s %s %s' failed: %s==%p, %s==%p", #X, #OP, #Y, #X, _ck_x, #Y, _ck_y); \
} while (0)
#define ck_assert_ptr_eq(X, Y) _ck_assert_ptr(X, ==, Y)
#define ck_assert_ptr_ne(X, Y) _ck_assert_ptr(X, !=, Y)
#endif

#endif
