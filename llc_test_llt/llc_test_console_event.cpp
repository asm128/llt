#include "../llc_console/llc_console_event.h"
#include "llc_test_core.h"

GDEFINE_ENUM_TYPE(CONSOLE_EVENT_TEST_RESULT, ::llc::u0_t);
GDEFINE_ENUM_VALUED(CONSOLE_EVENT_TEST_RESULT, COMMAND, 0, "Console command event did not survive the typed event roundtrip.");
GDEFINE_ENUM_VALUED(CONSOLE_EVENT_TEST_RESULT, STDOUT, 1, "Console stdout response did not survive the typed event roundtrip.");
GDEFINE_ENUM_VALUED(CONSOLE_EVENT_TEST_RESULT, STDERR, 2, "Console stderr response did not survive the typed event roundtrip.");
GDEFINE_ENUM_VALUED(CONSOLE_EVENT_TEST_RESULT, EXIT_CODE, 3, "Console exit-code response did not survive the typed event roundtrip.");

::llc::err_t test_console_event(::llc::ATestError & results, [[maybe_unused]] ::llc::vcst_t outputFolder) {
	auto verifyRoundTrip = [&results](::llc_console::CONSOLE_EVENT parentType, auto childType, ::llc::vcu0_t expected, CONSOLE_EVENT_TEST_RESULT testResult) -> ::llc::err_t {
		::llc::TEventQueue<::llc_console::CONSOLE_EVENT> events;
		if_fail_fe(::llc::eventEnqueueChild(events, parentType, childType, expected));
		LLC_TEST_REQUIREF(results, testResult, events.size() != 1, "Queued event count:%u.", events.size());
		::llc::au0_t saved;
		if_fail_fe(events[0]->Save(saved));
		::llc::vcu0_t serialized = saved.tplt as<::llc::u0_c>();
		::llc_console::EventConsole restored;
		if_fail_fe(restored.Load(serialized));
		::llc::SEventView<decltype(childType)> child;
		if_fail_fe(restored.ExtractChild(child));
		LLC_TEST_CHECKF(results, testResult, restored.Type != parentType || child.Type != childType || child.Data.size() != expected.size() || (expected.size() && 0 != memcmp(child.Data.begin(), expected.begin(), expected.size())) || serialized.size(), "Child bytes:%u expected:%u, trailing:%u.", child.Data.size(), expected.size(), serialized.size());
		rtrn 0;
	};

	cnst ::llc::vcst_t command = "uname -a";
	if_fail_fe(verifyRoundTrip(::llc_console::CONSOLE_EVENT_COMMAND, ::llc_console::CONSOLE_COMMAND_RUN, command.tplt as<::llc::u0_c>(), CONSOLE_EVENT_TEST_RESULT_COMMAND));

	cnst ::llc::sc_t stdoutText[] = "Linux melina";
	if_fail_fe(verifyRoundTrip(::llc_console::CONSOLE_EVENT_RESPONSE, ::llc_console::CONSOLE_RESPONSE_STDOUT, {(::llc::u0_c*)stdoutText, sizeof(stdoutText) - 1}, CONSOLE_EVENT_TEST_RESULT_STDOUT));
	cnst ::llc::sc_t stderrText[] = "permission denied";
	if_fail_fe(verifyRoundTrip(::llc_console::CONSOLE_EVENT_RESPONSE, ::llc_console::CONSOLE_RESPONSE_STDERR, {(::llc::u0_c*)stderrText, sizeof(stderrText) - 1}, CONSOLE_EVENT_TEST_RESULT_STDERR));
	cnst ::llc::u2_t exitCode = 127;
	if_fail_fe(verifyRoundTrip(::llc_console::CONSOLE_EVENT_RESPONSE, ::llc_console::CONSOLE_RESPONSE_EXIT_CODE, {(::llc::u0_c*)&exitCode, sizeof(exitCode)}, CONSOLE_EVENT_TEST_RESULT_EXIT_CODE));
	rtrn 0;
}
