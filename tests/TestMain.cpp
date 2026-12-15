#include "TestFramework.h"

#ifndef VOLTGUARD_TEST_SUITE_NAME
#define VOLTGUARD_TEST_SUITE_NAME "VoltGuard"
#endif

int main() { return vgtest::runAll(VOLTGUARD_TEST_SUITE_NAME); }
