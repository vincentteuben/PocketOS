//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - test
//

#pragma once
// Includes
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int TESTS = 0, ASSERTIONS = 0, FAILED = 0;
#define TEST( name ) static void name(); static struct reg_##name{reg_##name(){register_test(#name,name);}} reginst_##name; static void name()
typedef void ( *test_fn )();

struct test_case {
    const char* name;
    test_fn fn;
};

static test_case CASES[256];
static int CASE_COUNT = 0;

static void register_test( const char* n, test_fn f ) {
    if ( CASE_COUNT >= int( sizeof CASES / sizeof CASES[0] ) ) {
        fprintf( stderr, "test.h: no room for test %s, make CASES larger\n", n );
        abort();
    }
    CASES[CASE_COUNT++] = { n, f };
}
#define EXPECT_TRUE( x ) do{++ASSERTIONS;if(!(x)){++FAILED;printf("  FAIL %s:%d EXPECT_TRUE(%s)\n",__FILE__,__LINE__,#x);}}while(0)
#define EXPECT_FALSE( x ) EXPECT_TRUE(!(x))
#define EXPECT_EQ( a, b ) do{++ASSERTIONS;auto _a=(a);auto _b=(b);if(!(_a==_b)){++FAILED;printf("  FAIL %s:%d EXPECT_EQ(%s,%s) got %lld vs %lld\n",__FILE__,__LINE__,#a,#b,(long long)_a,(long long)_b);}}while(0)
#define EXPECT_STREQ( a, b ) do{++ASSERTIONS;const char*_a=(a),*_b=(b);if(strcmp(_a?_a:"",_b?_b:"")!=0){++FAILED;printf("  FAIL %s:%d EXPECT_STREQ got [%s] vs [%s]\n",__FILE__,__LINE__,_a?_a:"",_b?_b:"");}}while(0)
static int run_tests() {
    printf( "PocketOS tests: %d\n", CASE_COUNT );

    for ( int i = 0; i < CASE_COUNT; ++i ) {
        ++TESTS;
        printf( "[ RUN ] %s\n", CASES[i].name );

        int before = FAILED;
        CASES[i].fn();
        printf( "[ %s ] %s\n", before == FAILED ? " OK " : "FAIL", CASES[i].name );
    }

    printf( "Tests: %d, assertions: %d, failed: %d\n", TESTS, ASSERTIONS, FAILED );
    return FAILED ? 1 : 0;
}
