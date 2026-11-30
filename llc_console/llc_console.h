#include "llc_window.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_viewport.h"
#include "llc_console_event.h"

#ifndef LLC_CONSOLE_H_23627
#define LLC_CONSOLE_H_23627

stxp ::llc::u0_t LLC_CONSOLE_LINE_COUNT = 48;

stct SConsoleServerMessage { ::llc::u2_t Id = 0; ::llc_console::EventConsole Event = {}; };

stct SConsoleComponents {
	::llc::SWindow			& Window;
	::llc::SGUI			* GUI = {};
	::llc::cid_t			Desktop				= ::llc::CID_INVALID;
	::llc::cid_t			TerminalToolbar		= ::llc::CID_INVALID;
	::llc::cid_t			ConsoleTextControl = ::llc::CID_INVALID;
	::llc::aobj<::llc::string> ConsoleLines = {};
	::llc::aobj<::llc::string> LocalConsoleLines = {};
	::llc::acid			ConsoleControls = {};
	::llc::acid			TerminalActions = {};
	::llc::SViewport		ConsoleViewport = {};
	::llc::SInputBox		InputBox			= {};
	::llc::string			LocalCommandSubmitted = {};
	bool					LocalTerminalSelected = false;
	bool					LocalCommandPending = false;

	SConsoleComponents(::llc::SWindow & window) : Window(window) {}
};

#endif // LLC_CONSOLE_H_23627
