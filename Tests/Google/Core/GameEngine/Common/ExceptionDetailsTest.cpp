#include <gtest/gtest.h>

#include "Lib/BaseType.h"
#include "Common/Errors.h"
#include "Common/ExceptionDetails.h"

#include <stdexcept>
#include <string>

namespace
{

std::string describeThrown(void (*thrower)())
{
	try
	{
		thrower();
	}
	catch (...)
	{
		return DescribeCurrentException();
	}
	return std::string();
}

void throwOutOfRange()
{
	throw std::out_of_range("slot 13 of 12");
}

void throwErrorCode()
{
	throw ERROR_BUG;
}

void throwInt()
{
	throw 7;
}

} // namespace

TEST(ExceptionDetailsTest, AStandardExceptionGivesItsTypeAndMessage)
{
	InstallExceptionThrowRecorder();
	const std::string text = describeThrown(throwOutOfRange);
	EXPECT_NE(text.find("std::out_of_range: slot 13 of 12"), std::string::npos) << text;
}

TEST(ExceptionDetailsTest, AnEngineErrorGivesItsCode)
{
	InstallExceptionThrowRecorder();
	const std::string text = describeThrown(throwErrorCode);
	EXPECT_NE(text.find("ErrorCode 0xDEAD0001"), std::string::npos) << text;
}

TEST(ExceptionDetailsTest, AnotherTypeGivesItsName)
{
	InstallExceptionThrowRecorder();
	const std::string text = describeThrown(throwInt);
	EXPECT_EQ(text.rfind("int", 0), 0u) << text;
}

#if defined(_WIN32)
TEST(ExceptionDetailsTest, TheThrowSiteIsAModuleAndOffset)
{
	InstallExceptionThrowRecorder();
	const std::string text = describeThrown(throwOutOfRange);
	EXPECT_NE(text.find(", thrown at "), std::string::npos) << text;
	EXPECT_NE(text.find("+0x"), std::string::npos) << text;
}
#endif
