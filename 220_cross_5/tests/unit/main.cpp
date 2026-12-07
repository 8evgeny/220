#include "test_harness.hpp"

void register_pid_tests();
void register_old_pid_tests();
void register_slew_rate_limiter_tests();
void register_exponential_filter_tests();
void register_tracker_adapter_tests();
void register_control_improvement_tests();

int main()
{
    register_pid_tests();
    register_old_pid_tests();
    register_slew_rate_limiter_tests();
    register_exponential_filter_tests();
    register_tracker_adapter_tests();
    register_control_improvement_tests();

    return htest::harness().run();
}
