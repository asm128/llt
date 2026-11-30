#include "llc_console.h"

#include "llc_app_impl.h"
#include "llc_apod_serialize.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_runtime.h"
#include "llc_system_key.h"
#include "llc_path.h"
#include "llc_process_broker.h"
#include "llc_gui_control_list.h"
#include "llc_gui_composite.h"
#include "llc_client_app.h"
#include "llc_server_app.h"

#include <limits.h>
#include <atomic>
#include <memory>
#include <thread>

GDEFINE_ENUM_TYPE(CONSOLE_TERMINAL, ::llc::u0_t);
GDEFINE_ENUM_VALUED(CONSOLE_TERMINAL, LOCAL , 0, "LOCAL");
GDEFINE_ENUM_VALUED(CONSOLE_TERMINAL, REMOTE, 1, "REMOTE");

sttc ::llc::err_t consoleWrite(SConsoleComponents & app, ::llc::vcst_t message, bool local = false);

sttc ::llc::err_t processKeyboardEvent(SConsoleComponents & app, cnst ::llc::SEventView<::llc::EVENT_KEYBOARD> & keyboardEvent) {
	if(keyboardEvent.Type == ::llc::EVENT_KEYBOARD_SysDown && keyboardEvent.Data[0] == '\r')
		return ::llc::fullScreenToggle(app.Window);
	rtrn 0;
}

sttc ::llc::err_t processSystemEvent(SConsoleComponents & app, cnst ::llc::SEventSystem & systemEvent) {
	if(systemEvent.Type == ::llc::SYSTEM_EVENT_Keyboard)
		if_fail_fe(::llc::eventExtractAndHandle<::llc::EVENT_KEYBOARD>(systemEvent, [&app](cnst ::llc::SEventView<::llc::EVENT_KEYBOARD> & event) { rtrn ::processKeyboardEvent(app, event); }));
	rtrn 0;
}

sttc ::llc::err_t consoleRowsRefresh(SConsoleComponents & app, bool local) {
	::llc::aobj<::llc::string> & lines = local ? app.LocalConsoleLines : app.ConsoleLines;
	cnst ::llc::u2_t visibleCount = ::llc::min<::llc::u2_t>(app.ConsoleControls.size(), (::llc::u2_t)::llc::max(0, app.GUI->Controls.Placement[app.ConsoleTextControl].Area.Size.y / 21));
	cnst ::llc::u2_t first = lines.size() > visibleCount ? lines.size() - visibleCount : 0;
	return ::llc::view<::llc::cid_t>{app.ConsoleControls}.enumerate([&app, &lines, first, visibleCount](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst bool visible = i < visibleCount && first + i < lines.size();
		app.GUI->Controls.SetHidden(id, !visible);
		if(visible) {
			::llc::vcst_t text = lines[first + i];
			cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns(*app.GUI, id);
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), columns)));
			app.GUI->Controls.Text[id].Text = text;
			if_fail_fe(app.GUI->Controls.TextState[id].resize(text.size(), ::llc::STextState{}));
		}
		rtrn 0;
	});
}

sttc ::llc::err_t consoleWrite(SConsoleComponents & app, ::llc::vcst_t message, bool local) {
	::llc::aobj<::llc::string> & lines = local ? app.LocalConsoleLines : app.ConsoleLines;
	::llc::string & line = lines[lines.push_back({})];
	if_fail_fe(::llc::append_strings(line, message));
	if(lines.size() > 512)
		if_fail_fe(lines.remove(0));
	if(local == app.LocalTerminalSelected)
		return ::consoleRowsRefresh(app, local);
	rtrn 0;
}

sttc ::llc::err_t consoleOutputAppend(SConsoleComponents & app, ::llc::vcu0_t output, bool local = false) {
	::llc::vcst_t remaining = {(cnst char*)output.begin(), ::llc::min(output.size(), (::llc::u2_t)(64 * 1024))};
	while(remaining.size()) {
		::llc::vcst_t line = {}, next = {};
		cnst ::llc::err_t found = ::llc::split('\n', remaining, line, next);
		if(line.size() && line[line.size() - 1] == '\r')
			if_fail_fe(line.slice(line, 0, line.size() - 1));
		if_fail_fe(::consoleWrite(app, line, local));
		remaining = found < 0 ? ::llc::vcst_t{} : next;
	}
	rtrn 0;
}

sttc ::llc::err_t consoleSubmit(SConsoleComponents & app, ::llc::apobj<::llc_console::EventConsole> & eventsToSend) {
	if(0 == app.InputBox.Text.size())
		rtrn 0;
	cnst ::llc::vcst_t command = {app.InputBox.Text.begin(), app.InputBox.Text.size()};
	if(app.LocalTerminalSelected) {
		if(app.LocalCommandPending) {
			if_fail_fe(::consoleWrite(app, "Previous local command is still running.", true));
		}
		else {
			app.LocalCommandSubmitted = command;
			app.LocalCommandPending = true;
			::llc::string prompt = {};
			if_fail_fe(::llc::append_strings(prompt, ::llc::vcst_t{"> "}, command));
			if_fail_fe(::consoleWrite(app, prompt, true));
		}
	}
	else {
		if_fail_fe(::llc::eventEnqueueChild(eventsToSend, ::llc_console::CONSOLE_EVENT_COMMAND, ::llc_console::CONSOLE_COMMAND_RUN, command));
		::llc::string prompt = {};
		if_fail_fe(::llc::append_strings(prompt, ::llc::vcst_t{"> "}, command));
		if_fail_fe(::consoleWrite(app, prompt));
	}
	app.InputBox.Text.clear();
	rtrn ::llc::controlTextSet(*app.GUI, app.InputBox.IdText, {});
}

sttc ::llc::err_t consoleViewportSetup(SConsoleComponents & app) {
	::llc::SGUI & gui = *app.GUI;
	gui.SelectedFont = 7;
	app.Desktop = ::llc::createScreenLayout(gui);
	if(app.Desktop < 0)
		rtrn app.Desktop;
	if_fail_fe(::llc::viewportInitialize(gui, app.ConsoleViewport));
	if_fail_fe(::llc::controlSetParent(gui, app.ConsoleViewport.IdControl, app.Desktop));
	::llc::SControlPlacement & viewportRoot = gui.Controls.Placement[app.ConsoleViewport.IdControl];
	viewportRoot.Area.Offset = {16, 54};
	viewportRoot.Area.Size = {1184, 566};
	viewportRoot.Border = {1, 1, 1, 1};
	viewportRoot.Margin = {};
	app.ConsoleTextControl = app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	gui.Controls.Text[app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE]].Text = "REMOTE CONSOLE";
	gui.Controls.Text[app.ConsoleTextControl].FontSelected = 7;
	gui.Controls.Text[app.ConsoleTextControl].Align = ::llc::ALIGN_TOP_LEFT;
	gui.Controls.Placement[app.ConsoleTextControl].Area.Size = {1176, 518};
	::llc::vcst_t labels[LLC_CONSOLE_LINE_COUNT] = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Border = {1, 1, 1, 1};
	row.Margin = {1, 1, 1, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, {labels, ::llc::size(labels)}, app.ConsoleTextControl, row, ::llc::ALIGN_CENTER_LEFT, app.ConsoleControls));
	if_fail_fe(app.ConsoleControls.for_each([&gui](cnst ::llc::cid_t & id) -> ::llc::err_t { gui.Controls.Text[id].FontSelected = 7; rtrn 0; }));
	app.TerminalToolbar = ::llc::controlCreateChild(gui, app.Desktop);
	if(app.TerminalToolbar < 0)
		rtrn app.TerminalToolbar;
	gui.Controls.Placement[app.TerminalToolbar].Align = ::llc::ALIGN_TOP_LEFT;
	gui.Controls.Placement[app.TerminalToolbar].Area = {{16, 12}, {192, 32}};
	gui.Controls.Draw[app.TerminalToolbar].NoBorder = true;
	gui.Controls.Draw[app.TerminalToolbar].NoClient = true;
	::llc::SControlPlacement terminalButtons = {};
	terminalButtons.Align = ::llc::ALIGN_TOP_LEFT;
	terminalButtons.Area.Size = {96, 32};
	terminalButtons.Border = {1, 1, 1, 1};
	terminalButtons.Margin = {};
	if_fail_fe(::llc::guiCreateControlList<CONSOLE_TERMINAL>(gui, ::llc::DIRECTION_RIGHT, app.TerminalToolbar, terminalButtons, ::llc::ALIGN_CENTER, app.TerminalActions));
	if_fail_fe(::llc::inputBoxCreate(app.InputBox, gui, app.Desktop));
	app.InputBox.MaxLength = 1024;
	gui.Controls.Placement[app.InputBox.IdRoot].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Placement[app.InputBox.IdRoot].Area.Offset.y = 12;
	gui.Controls.Placement[app.InputBox.IdRoot].Area.Size.y = gui.Controls.Placement[app.InputBox.IdText].Area.Size.y;
	gui.Controls.SetHidden(app.InputBox.VirtualKeyboard.IdRoot, true);
	if_fail_fe(app.InputBox.Edit(gui, true));
	if_fail_fe(::llc::guiUpdateMetrics(gui, app.Window.Size, true));
	rtrn ::consoleRowsRefresh(app, false);
}

sttc ::llc::err_t consoleComponentsUpdate(SConsoleComponents & app, ::llc::apobj<::llc_console::EventConsole> & eventsToSend, bool systemRequestedExit) {
	if(systemRequestedExit || app.Window.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(app.Window.EventQueue.for_each([&app](cnst ::llc::pobj<::llc::SEventSystem> & event) { rtrn ::processSystemEvent(app, *event); }));
	if(app.GUI->Controls.IsAction(app.TerminalActions[CONSOLE_TERMINAL_LOCAL])) {
		app.LocalTerminalSelected = true;
		::llc::controlTextSet(*app.GUI, app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE], "LOCAL CONSOLE");
		if_fail_fe(::consoleRowsRefresh(app, true));
	}
	if(app.GUI->Controls.IsAction(app.TerminalActions[CONSOLE_TERMINAL_REMOTE])) {
		app.LocalTerminalSelected = false;
		::llc::controlTextSet(*app.GUI, app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE], "REMOTE CONSOLE");
		if_fail_fe(::consoleRowsRefresh(app, false));
	}
	if(app.InputBox.Editing) {
		::llc::acid processableControls = {};
		if_fail_fe(::llc::guiGetProcessableControls(*app.GUI, processableControls));
		cnst ::llc::err_t inputResult = app.InputBox.Update(*app.GUI, app.InputBox.VirtualKeyboard, app.Window.EventQueue, processableControls);
		if_fail_fe(inputResult);
		if(INT_MAX == inputResult) {
			if_fail_fe(::consoleSubmit(app, eventsToSend));
			if_fail_fe(app.InputBox.Edit(*app.GUI, true));
		}
	}
	else if(app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(::llc::viewportIsPressed(*app.GUI, app.ConsoleViewport))
		if_fail_fe(::llc::viewportActivate(*app.GUI, app.Desktop, {&app.ConsoleViewport, 1}, 0));
	if(app.GUI->Controls.IsAction(app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_CLOSE]))
		app.GUI->Controls.SetHidden(app.ConsoleViewport.IdControl, true);
	if(app.GUI->Controls.IsPressed(app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE]) && (app.Window.Input->MouseCurrent.Deltas.x || app.Window.Input->MouseCurrent.Deltas.y)) {
		app.GUI->Controls.Placement[app.ConsoleViewport.IdControl].Area.Offset += {(::llc::s1_t)app.Window.Input->MouseCurrent.Deltas.x, (::llc::s1_t)app.Window.Input->MouseCurrent.Deltas.y};
		if_fail_fe(::llc::controlMetricsInvalidate(*app.GUI, app.ConsoleViewport.IdControl));
	}
	if(app.GUI->Controls.IsPressed(app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_RIGHT]) && (app.Window.Input->MouseCurrent.Deltas.x || app.Window.Input->MouseCurrent.Deltas.y)) {
		const ::llc::n2s1_t delta = {(::llc::s1_t)app.Window.Input->MouseCurrent.Deltas.x, (::llc::s1_t)app.Window.Input->MouseCurrent.Deltas.y};
		app.GUI->Controls.Placement[app.ConsoleViewport.IdControl].Area.Size += delta;
		app.GUI->Controls.Placement[app.ConsoleTextControl].Area.Size += delta;
		app.ConsoleViewport.UnfoldedSize = app.GUI->Controls.Placement[app.ConsoleViewport.IdControl].Area.Size;
		if_fail_fe(::llc::controlMetricsInvalidate(*app.GUI, app.ConsoleViewport.IdControl));
		if_fail_fe(::consoleRowsRefresh(app, app.LocalTerminalSelected));
	}
	if(app.GUI->Controls.IsHovered(app.ConsoleViewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE]))
		if_fail_fe(app.Window.EventQueue.for_each([&app](cnst ::llc::pobj<::llc::SEventSystem> & event) -> ::llc::err_t {
			if(event->Type != ::llc::SYSTEM_EVENT_Mouse) rtrn 0;
			::llc::SEventView<::llc::EVENT_MOUSE> mouse = {};
			if_fail_fe(event->ExtractChild(mouse));
			if(mouse.Type != ::llc::EVENT_MOUSE_DoubleClick || mouse.Data[0] != 0) rtrn 0;
			return ::llc::viewportFold(*app.GUI, app.ConsoleViewport);
		}));
	rtrn ::llc::guiUpdateMetrics(*app.GUI, app.Window.Size, false);
}

sttc ::llc::err_t consoleComponentsDraw(SConsoleComponents & app, ::llc::g8bgra target) {
	if_fail_fe(target.fill(::llc::SColorBGRA{16, 14, 12}));
	rtrn ::llc::guiDraw(*app.GUI, target);
}

#define LLC_CONSOLE_TITLE "LLC console"
stct SConsoleRemoteWork {
	::llc::u2_t ClientIndex = 0;
	::llc::SProcessBrokerJob Job = {};
	::llc::err_t Result = 0;
	::std::atomic<::llc::s2_t> Status = 0;
};

stct SApplication {
	::llc::SFramework	Framework;
	::llc::pobj<::llc::SGUI> GUI = {};
	SConsoleComponents	Console;
	::llc::SClient		Client = {};
	::llc::SServer		Server = {};
	::llc::apobj<::llc_console::EventConsole> ClientEventsToSend = {};
	::llc::apobj<::llc_console::EventConsole> ClientEventsReceived = {};
	::llc::apobj<::SConsoleServerMessage> ServerEventsToSend = {};
	::llc::apobj<::SConsoleServerMessage> ServerEventsReceived = {};
	::llc::aobj<::std::shared_ptr<SConsoleRemoteWork>> RemoteJobs = {};
	::std::shared_ptr<SConsoleRemoteWork> LocalJob = {};
	bool				ServerMode = false;
	bool				CommandPending = false;

	SApplication(::llc::SRuntimeValues & runtimeValues)
		: Framework(runtimeValues), Console(Framework.RootWindow) {
		if(!Framework.GUI)
			Framework.GUI.create();
		GUI = Framework.GUI;
		Console.GUI = GUI.get_ref()->Instance;
	}
};

sttc ::llc::err_t consoleQueueServerEvent(SApplication & app, ::llc::u2_t clientIndex, cnst ::llc_console::EventConsole & event) {
	::llc::pobj<::SConsoleServerMessage> message;
	if_null_fe(message.create());
	message->Id = clientIndex;
	message->Event = event;
	rtrn app.ServerEventsToSend.push_back(message);
}

sttc ::llc::err_t consoleQueueServerResponse(SApplication & app, ::llc::u2_t clientIndex, ::llc_console::CONSOLE_RESPONSE responseType, ::llc::vcu0_t data) {
	::llc_console::EventConsole event{::llc_console::CONSOLE_EVENT_RESPONSE};
	if_fail_fe(::llc::eventWrapChild(event, responseType, data));
	rtrn ::consoleQueueServerEvent(app, clientIndex, event);
}

sttc ::llc::err_t consoleQueueServerExit(SApplication & app, ::llc::u2_t clientIndex, ::llc::u2_t exitCode) {
	::llc_console::EventConsole event{::llc_console::CONSOLE_EVENT_RESPONSE};
	if_fail_fe(::llc::eventWrapChild(event, ::llc_console::CONSOLE_RESPONSE_EXIT_CODE, ::llc::view<cnst ::llc::u2_t>{&exitCode, 1}));
	rtrn ::consoleQueueServerEvent(app, clientIndex, event);
}

sttc ::llc::err_t consoleBrokerJobPrepare(::llc::SProcessBrokerJob & job, ::llc::vcst_t command) {
#if defined(LLC_WINDOWS)
	char systemDirectory[MAX_PATH] = {};
	cnst UINT directoryLength = ::GetSystemDirectoryA(systemDirectory, ::llc::size(systemDirectory));
	if_zero_fef(directoryLength && directoryLength < ::llc::size(systemDirectory), "GetSystemDirectoryA size:%u.", directoryLength);
	if_fail_fe(::llc::pathNameCompose(::llc::vcst_t{systemDirectory, directoryLength}, "cmd.exe", job.CommandLineApp));
	job.CommandLine = "cmd.exe /Q /D";
#elif defined(LLC_LINUX)
	job.CommandLineApp = "/bin/sh";
	job.CommandLine = "sh -s";
#else
	if_true_fef(true, "%s", "Remote command execution is unsupported on this platform.");
#endif
	::llc::aobj<::llc::vcst_t> environmentViews = {};
	if_fail_fe(::llc::viewsFromEnvp(environmentViews, environ));
	::llc::as0_t environment = {};
	if_fail_fe(::llc::environmentBlock(environment, environmentViews));
	if_fail_fe(job.Request.append((cnst ::llc::u0_t*)environment.begin(), environment.size()));
	if_fail_fe(job.Request.append((cnst ::llc::u0_t*)command.begin(), command.size()));
#if defined(LLC_WINDOWS)
	stxp char shellTail[] = "\r\nexit\r\n";
#else
	stxp char shellTail[] = "\nexit\n";
#endif
	rtrn job.Request.append((cnst ::llc::u0_t*)shellTail, ::llc::size(shellTail) - 1);
}

sttc ::llc::err_t consoleStartRemoteCommand(SApplication & app, ::llc::u2_t clientIndex, ::llc::vcu0_t command) {
	::std::shared_ptr<SConsoleRemoteWork> work = ::std::make_shared<SConsoleRemoteWork>();
	work->ClientIndex = clientIndex;
	if_fail_fe(::consoleBrokerJobPrepare(work->Job, {(cnst char*)command.begin(), command.size()}));
	cnst ::llc::err_t recycled = app.RemoteJobs.find([](cnst ::std::shared_ptr<SConsoleRemoteWork> & candidate) { rtrn candidate->Status.load(::std::memory_order_acquire) == 2; });
	if(recycled >= 0)
		app.RemoteJobs[(::llc::u2_t)recycled] = work;
	else if_fail_fe(app.RemoteJobs.push_back(work));
	::std::thread([work] {
		work->Result = ::llc::processBrokerRun(work->Job);
		work->Status.store(1, ::std::memory_order_release);
	}).detach();
	return 0;
}

sttc ::llc::err_t consoleHandleCommandEvent(SApplication & app, ::llc::u2_t clientIndex, cnst ::llc_console::EventConsole & event) {
	if(event.Type != ::llc_console::CONSOLE_EVENT_COMMAND)
		rtrn 0;
	cnst ::llc::err_t result = ::llc::eventExtractAndHandle<::llc_console::CONSOLE_COMMAND, ::llc_console::CONSOLE_EVENT>(event, [&app, clientIndex](cnst ::llc::SEventView<::llc_console::CONSOLE_COMMAND> & child) {
		if(child.Type != ::llc_console::CONSOLE_COMMAND_RUN)
			rtrn 0;
		rtrn ::consoleStartRemoteCommand(app, clientIndex, child.Data);
	});
	rtrn result;
}


sttc ::llc::err_t consoleReceiveServerEvents(SApplication & app) {
	rtrn app.Server.QueueReceived.for_each([&app](::llc::TPacketQueue & messages) {
		cnst ::llc::err_t result = messages.enumerate([&app](::llc::u2_t & clientIndex, ::llc::pobj<::llc::SMessage> & message) {
			if(!message || 0 == message->Payload.size())
				rtrn 0;
			::llc::pobj<::SConsoleServerMessage> event;
			if_null_fe(event.create());
			event->Id = clientIndex;
			::llc::vcu0_t input = message->Payload;
			if_fail_fe(event->Event.Load(input));
			rtrn app.ServerEventsReceived.push_back(event);
		});
		if(::llc::failed(result))
			return result;
		return messages.clear();
	});
}

sttc ::llc::err_t consoleHandleServerEvents(SApplication & app) {
	if_fail_fe(app.ServerEventsReceived.for_each([&app](::llc::pobj<::SConsoleServerMessage> & message) {
		if(!message)
			rtrn 0;
		rtrn ::consoleHandleCommandEvent(app, message->Id, message->Event);
	}));
	rtrn app.ServerEventsReceived.clear();
}

sttc ::llc::err_t consoleQueueServerPackets(SApplication & app) {
	if_fail_fe(app.ServerEventsToSend.for_each([&app](::llc::pobj<::SConsoleServerMessage> & message) {
		if(!message)
			rtrn 0;
		if(app.Server.QueueToSend.size() <= message->Id)
			if_fail_fe(app.Server.QueueToSend.resize(message->Id + 1));
		if(!app.Server.QueueToSend[message->Id])
			if_null_fe(app.Server.QueueToSend[message->Id].create());
		::llc::pobj<::llc::au0_t> payload;
		if_null_fe(payload.create());
		if_fail_fe(message->Event.Save(*payload));
		return app.Server.QueueToSend[message->Id]->push_back(payload);
	}));
	rtrn app.ServerEventsToSend.clear();
}

sttc ::llc::err_t consolePublishCompleted(SApplication & app, SConsoleRemoteWork & work) {
	cnst ::llc::u2_t outputSize = ::llc::min<::llc::u2_t>(work.Job.Response.size(), 60000);
	cnst ::llc::u2_t errorSize = ::llc::min<::llc::u2_t>(work.Job.ErrorOutput.size(), 60000);
	if(outputSize)
		if_fail_fe(::consoleQueueServerResponse(app, work.ClientIndex, ::llc_console::CONSOLE_RESPONSE_STDOUT, {work.Job.Response.begin(), outputSize}));
	if(errorSize)
		if_fail_fe(::consoleQueueServerResponse(app, work.ClientIndex, ::llc_console::CONSOLE_RESPONSE_STDERR, {work.Job.ErrorOutput.begin(), errorSize}));
#if defined(LLC_LINUX)
	::llc::u2_t exitCode = work.Job.Process.ExitCode;
#else
	::llc::u2_t exitCode = ::llc::failed(work.Result) ? 1 : 0;
#endif
	if(::llc::failed(work.Result) && 0 == errorSize) {
		stxp char failure[] = "Remote command broker failed.\n";
		if_fail_fe(::consoleQueueServerResponse(app, work.ClientIndex, ::llc_console::CONSOLE_RESPONSE_STDERR, {(cnst ::llc::u0_t*)failure, (::llc::u2_t)(::llc::size(failure) - 1)}));
	}
	if(::llc::failed(work.Result))
		exitCode = 1;
	if_fail_fe(::consoleQueueServerExit(app, work.ClientIndex, exitCode));
	work.Status.store(2, ::std::memory_order_release);
	work.Job.Response.clear();
	work.Job.ErrorOutput.clear();
	rtrn 0;
}

sttc ::llc::err_t consoleServerUpdate(SApplication & app) {
	if_fail_fe(::llc::serverUpdate(app.Server, *app.GUI));
	if_fail_fe(::consoleReceiveServerEvents(app));
	if_fail_fe(::consoleHandleServerEvents(app));
	if_fail_fe(app.RemoteJobs.for_each([&app](::std::shared_ptr<SConsoleRemoteWork> & work) {
		if(work && work->Status.load(::std::memory_order_acquire) == 1)
			if_fail_fe(::consolePublishCompleted(app, *work));
		return 0;
	}));
	rtrn ::consoleQueueServerPackets(app);
}

sttc ::llc::err_t consoleClientSendEvents(SApplication & app) {
	if_fail_fe(app.ClientEventsToSend.for_each([&app](::llc::pobj<::llc_console::EventConsole> & event) {
		::llc::pobj<::llc::au0_t> payload;
		if_null_fe(payload.create());
		if_fail_fe(event->Save(*payload));
		return app.Client.QueueToSend.push_back(payload);
	}));
	if(app.ClientEventsToSend.size())
		app.CommandPending = true;
	return app.ClientEventsToSend.clear();
}

sttc ::llc::err_t consoleReceiveClientEvents(SApplication & app) {
	if_fail_fe(app.Client.QueueReceived.for_each([&app](::llc::pobj<::llc::SMessage> & message) {
		if(!message || 0 == message->Payload.size())
			rtrn 0;
		::llc::pobj<::llc_console::EventConsole> event;
		if_null_fe(event.create());
		::llc::vcu0_t input = message->Payload;
		if_fail_fe(event->Load(input));
		rtrn app.ClientEventsReceived.push_back(event);
	}));
	rtrn app.Client.QueueReceived.clear();
}

sttc ::llc::err_t consoleHandleClientEvents(SApplication & app) {
	if_fail_fe(app.ClientEventsReceived.for_each([&app](::llc::pobj<::llc_console::EventConsole> & event) {
		if(!event || event->Type != ::llc_console::CONSOLE_EVENT_RESPONSE)
			rtrn 0;
		cnst ::llc::err_t result = ::llc::eventExtractAndHandle<::llc_console::CONSOLE_RESPONSE, ::llc_console::CONSOLE_EVENT>(*event, [&app](cnst ::llc::SEventView<::llc_console::CONSOLE_RESPONSE> & child) {
			if(child.Type == ::llc_console::CONSOLE_RESPONSE_STDOUT)
				return ::consoleOutputAppend(app.Console, child.Data);
			if(child.Type == ::llc_console::CONSOLE_RESPONSE_STDERR) {
				if_fail_fe(::consoleWrite(app.Console, "[stderr]"));
				return ::consoleOutputAppend(app.Console, child.Data);
			}
			if(child.Type == ::llc_console::CONSOLE_RESPONSE_EXIT_CODE) {
				::llc::u2_t exitCode = 0;
				::llc::vcu0_t outputBytes = child.Data;
				if_fail_fe(::llc::loadPOD(outputBytes, exitCode));
				::llc::astsc_t<32> exitText = {};
				if_fail_fe(::llc::sprintf_s(exitText.Storage, "[exit %u]\n", exitCode));
				app.CommandPending = false;
				return ::consoleWrite(app.Console, {exitText.Storage, (::llc::u2_t)-1});
			}
			return 0;
		});
		return result;
	}));
	rtrn app.ClientEventsReceived.clear();
}

sttc ::llc::err_t consoleClientUpdate(SApplication & app) {
	if_fail_fe(::consoleClientSendEvents(app));
	if_fail_fe(::llc::clientUpdate(app.Client, *app.GUI));
	if_fail_fe(::consoleReceiveClientEvents(app));
	return ::consoleHandleClientEvents(app);
}

sttc ::llc::err_t consoleLocalUpdate(SApplication & app) {
	if(app.Console.LocalCommandSubmitted.size()) {
		app.LocalJob = ::std::make_shared<SConsoleRemoteWork>();
		if_fail_fe(::consoleBrokerJobPrepare(app.LocalJob->Job, app.Console.LocalCommandSubmitted));
		app.Console.LocalCommandSubmitted.clear();
		::std::shared_ptr<SConsoleRemoteWork> work = app.LocalJob;
		::std::thread([work] {
			work->Result = ::llc::processBrokerRun(work->Job);
			work->Status.store(1, ::std::memory_order_release);
		}).detach();
	}
	if(!app.LocalJob || app.LocalJob->Status.load(::std::memory_order_acquire) != 1)
		rtrn 0;
	cnst ::llc::u2_t outputSize = ::llc::min<::llc::u2_t>(app.LocalJob->Job.Response.size(), 60000);
	cnst ::llc::u2_t errorSize = ::llc::min<::llc::u2_t>(app.LocalJob->Job.ErrorOutput.size(), 60000);
	if(outputSize)
		if_fail_fe(::consoleOutputAppend(app.Console, {app.LocalJob->Job.Response.begin(), outputSize}, true));
	if(errorSize) {
		if_fail_fe(::consoleWrite(app.Console, "[stderr]", true));
		if_fail_fe(::consoleOutputAppend(app.Console, {app.LocalJob->Job.ErrorOutput.begin(), errorSize}, true));
	}
	if(::llc::failed(app.LocalJob->Result) && 0 == errorSize)
		if_fail_fe(::consoleWrite(app.Console, "Local command broker failed.", true));
#if defined(LLC_LINUX)
	::llc::u2_t exitCode = app.LocalJob->Job.Process.ExitCode;
#else
	::llc::u2_t exitCode = ::llc::failed(app.LocalJob->Result) ? 1 : 0;
#endif
	if(::llc::failed(app.LocalJob->Result))
		exitCode = 1;
	::llc::astsc_t<32> exitText = {};
	if_fail_fe(::llc::sprintf_s(exitText.Storage, "[exit %u]", exitCode));
	if_fail_fe(::consoleWrite(app.Console, {exitText.Storage, (::llc::u2_t)-1}, true));
	app.LocalJob->Status.store(2, ::std::memory_order_release);
	app.LocalJob.reset();
	app.Console.LocalCommandPending = false;
	rtrn 0;
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::consoleViewportSetup(app.Console));
	if(::llc::argsOptionIndex(app.Framework.RuntimeValues.EntryPointArgs, "server") >= 0)
		app.ServerMode = true;
	::llc::err_t appNodeIndex = 0;
	if_fail_fe(::llc::tcpipInitialize());
	if(app.ServerMode) {
		if_fail_fe(appNodeIndex = ::llc::jsonExpressionResolve("application.test_udp_server", app.Framework.JSONConfig.Reader, 0));
		if_fail_fe(::llc::loadServerConfig(app.Framework.JSONConfig.Reader, appNodeIndex, app.Server.Port, app.Server.Adapter));
		if_fail_fe(::llc::setupGUI(app.Server.UI, *app.GUI));
		app.GUI->Controls.SetHidden(app.Server.UI.Root, true);
		if_fail_fe(::llc::serverStart(app.Server, *app.GUI));
		if_fail_fe(::consoleWrite(app.Console, "Remote command server listening on port"));
		if_fail_fe(::consoleWrite(app.Console, app.Server.Port));
	}
	else {
		if_fail_fe(appNodeIndex = ::llc::jsonExpressionResolve("application.test_udp_client", app.Framework.JSONConfig.Reader, 0));
		if_fail_fe(::llc::loadClientConfig(app.Framework.JSONConfig.Reader, appNodeIndex, app.Client.RemoteIp, app.Client.RemotePort));
		if_fail_fe(::llc::setupGUI(app.Client.UI, *app.GUI));
		app.GUI->Controls.SetHidden(app.Client.UI.Root, true);
		if_fail_fe(::llc::clientConnect(app.Client, *app.GUI));
		::llc::string connection = {};
		if_fail_fe(::llc::append_strings(connection, ::llc::vcst_t{"Connecting to "}, app.Client.RemoteIp, ::llc::vcst_t{":"}, app.Client.RemotePort));
		if_fail_fe(::consoleWrite(app.Console, connection));
	}
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	if(app.ServerMode) {
		if_fail_fe(::llc::serverStop(app.Server.SocketServer));
	}
	else if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED) {
		if_fail_fe(::llc::clientDisconnect(app.Client.SocketClient));
	}
	if_fail_fe(::llc::tcpipShutdown());
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t result = ::llc::updateFramework(app.Framework);
	if(result)
		rtrn result;
	cnst ::llc::err_t resultGUI = ::consoleComponentsUpdate(app.Console, app.ClientEventsToSend, false);
	if(::llc::failed(resultGUI))
		rtrn resultGUI;
	if_fail_fe(::consoleLocalUpdate(app));
	if(app.ServerMode) {
		if_fail_fe(::consoleServerUpdate(app));
	}
	else {
		if_fail_fe(::consoleClientUpdate(app));
	}
	::llc::sleep(1);
	rtrn 0;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	rtrn ::consoleComponentsDraw(app.Console, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_CONSOLE_TITLE)





