#include "test.h"
#include "fixture.h"
TEST(CoreRegistry_ValueAndCapacity){using namespace pocketos;FixedRegistry<2> r;EXPECT_TRUE(r.set("/a",PocketOSValue::integer(7),1));EXPECT_TRUE(r.set("/b",PocketOSValue::boolean(true),2));EXPECT_FALSE(r.set("/c",PocketOSValue::real(3),3));EXPECT_EQ(r.get_int("/a"),7);EXPECT_TRUE(r.get_bool("/b"));EXPECT_EQ(r.size(),2u);EXPECT_STREQ(r.nth(0)->path,"/a");EXPECT_TRUE(registry_hash("abc")!=0);EXPECT_TRUE(value_equal(PocketOSValue::integer(1),PocketOSValue::integer(1)));EXPECT_FALSE(value_equal(PocketOSValue::integer(1),PocketOSValue::integer(2)));}
