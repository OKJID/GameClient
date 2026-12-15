#pragma once

#include <string>

// Records the type and the frames of every C++ exception thrown on a thread, so a catch all can say what it caught and where it
// came from. Installing it again does nothing.
void InstallExceptionThrowRecorder();

// Describes the exception being handled: its type, the engine error code or the message of a standard exception, and on Windows
// the frames of its throw as module and offset. Call it only inside a catch block.
std::string DescribeCurrentException();
