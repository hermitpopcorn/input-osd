#include <windows.h>
#include <string>
#include <vector>

#define LOOP_TIMER_MS 100
#define SHOW_DURATION_MS 2000
#define WINDOW_ALPHA 220
#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_EXIT 1001
#define TIMER_HIDE 2001

struct WindowData {
	std::vector<HWND> osdWindows;
	HKL lastLayout = nullptr;
	std::wstring displayText = L"";
	bool hidden = true;
};

struct MonitorEnumProcParameters {
	HINSTANCE hInst = nullptr;
	WindowData* windowData = nullptr;
};

void AddTrayIcon(HWND hwnd) {
	NOTIFYICONDATAW nid = { sizeof(nid) };
	nid.hWnd = hwnd;
	nid.uID = 1;
	nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	nid.uCallbackMessage = WM_TRAYICON;
	nid.hIcon = LoadIcon(NULL, IDI_INFORMATION);
	lstrcpyW(nid.szTip, L"Input Language OSD");

	Shell_NotifyIconW(NIM_ADD, &nid);
}

BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData) {
	MonitorEnumProcParameters* params = reinterpret_cast<MonitorEnumProcParameters*>(dwData);

	HWND hwnd = CreateWindowExW(
		WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
		L"InputLanguageOSD", L"OSD", WS_POPUP,
		lprcMonitor->left + 50,
		lprcMonitor->top + 50,
		150, 50,
		NULL, NULL, params->hInst, NULL
	);

	if (hwnd) {
		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(params->windowData));
		params->windowData->osdWindows.push_back(hwnd);
	}
	return TRUE;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	switch (msg) {
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);

		RECT rect;
		GetClientRect(hwnd, &rect);
		HBRUSH hBrush = CreateSolidBrush(RGB(30, 30, 30));
		FillRect(hdc, &rect, hBrush);
		DeleteObject(hBrush);

		auto* windowData = reinterpret_cast<WindowData*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
		if (windowData) {
			SetTextColor(hdc, RGB(255, 255, 255));
			SetBkMode(hdc, TRANSPARENT);
			DrawTextW(hdc, windowData->displayText.c_str(), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			SetLayeredWindowAttributes(hwnd, 0, WINDOW_ALPHA, LWA_ALPHA);
		}

		EndPaint(hwnd, &ps);
	} break;
	case WM_DESTROY: {
		PostQuitMessage(0);
	} break;
	case WM_TIMER:
		if (wParam == TIMER_HIDE) {
			auto* windowData = reinterpret_cast<WindowData*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
			if (windowData) {
				windowData->hidden = true; // ! Runs multiple times for each monitor. No harm I guess?
			}
			ShowWindow(hwnd, SW_HIDE);
			KillTimer(hwnd, TIMER_HIDE);
		}
		break;
	case WM_TRAYICON:
		if (LOWORD(lParam) == WM_RBUTTONUP) {
			POINT curPoint;
			GetCursorPos(&curPoint);

			HMENU hMenu = CreatePopupMenu();
			InsertMenuW(hMenu, 0, MF_BYPOSITION | MF_STRING, ID_TRAY_EXIT, L"Exit OSD");

			SetForegroundWindow(hwnd); // Required to make the menu disappear when clicking away

			TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, curPoint.x, curPoint.y, 0, hwnd, NULL);
			DestroyMenu(hMenu);
		}
		break;
	case WM_COMMAND:
		if (LOWORD(wParam) == ID_TRAY_EXIT) {
			NOTIFYICONDATAW nid = { sizeof(nid) };
			nid.hWnd = hwnd;
			nid.uID = 1;
			Shell_NotifyIconW(NIM_DELETE, &nid);

			PostQuitMessage(0);
		}
		break;
	default:
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}
	return 0;
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR lpCmdLine, _In_ int nCmdShow) {
	WNDCLASSW wc = { 0 };
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = L"InputLanguageOSD";
	wc.hbrBackground = NULL;
	auto reg = RegisterClassW(&wc);
	if (!reg && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
		return 1;
	}

	WindowData* windowData = new WindowData();
	windowData->lastLayout = NULL;
	{
		MonitorEnumProcParameters* params = new MonitorEnumProcParameters();
		params->hInst = hInstance;
		params->windowData = windowData;
		EnumDisplayMonitors(NULL, NULL, MonitorEnumProc, reinterpret_cast<LPARAM>(params));
		if (windowData->osdWindows.size() > 0) {
			AddTrayIcon(windowData->osdWindows.front());
		}
		delete params;
	}

	MSG msg = { 0 };
	while (msg.message != WM_QUIT) {
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}

		HWND foreground = GetForegroundWindow();
		if (!foreground) { continue; }
		DWORD threadId = GetWindowThreadProcessId(foreground, NULL);
		HKL currentLayout = GetKeyboardLayout(threadId);

		if (currentLayout != windowData->lastLayout) {
			windowData->lastLayout = currentLayout;

			windowData->displayText.resize(LOCALE_NAME_MAX_LENGTH);
			LCIDToLocaleName(MAKELCID(LOWORD(currentLayout), SORT_DEFAULT), windowData->displayText.data(), LOCALE_NAME_MAX_LENGTH, 0);
			windowData->displayText.resize(wcslen(windowData->displayText.c_str()));

			for (auto hwnd : windowData->osdWindows) {
				InvalidateRect(hwnd, NULL, FALSE);
				if (windowData->hidden) {
					SetLayeredWindowAttributes(hwnd, 0, 0, LWA_ALPHA); // Set alpha to 0 first to prevent showing old cached display
					ShowWindow(hwnd, SW_SHOWNA); // Use SW_SHOWNA to avoid stealing focus
				}
				KillTimer(hwnd, TIMER_HIDE);
				SetTimer(hwnd, TIMER_HIDE, SHOW_DURATION_MS, NULL);
			}
			windowData->hidden = false;
		}

		Sleep(LOOP_TIMER_MS);
	}

	delete windowData;
	return (int)msg.wParam;
}
