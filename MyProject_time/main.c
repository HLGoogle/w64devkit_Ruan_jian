#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <time.h>

// NTP时间起点是1900年，Unix时间起点是1970年，二者差值为 2208988800 秒
#define NTP_TIMESTAMP_DELTA 2208988800ull

// 全局变量保存界面显示的提示状态
wchar_t g_StatusText[256] = L"程序已启动，即将联网...";

// 联网同步时间的核心函数
BOOL SyncTime() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        lstrcpyW(g_StatusText, L"网络初始化失败！");
        return FALSE;
    }

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        lstrcpyW(g_StatusText, L"创建 Socket 失败！");
        WSACleanup();
        return FALSE;
    }

    // 设置接收超时时间（3秒）
    DWORD timeout = 3000; 
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    // 解析阿里云NTP服务器地址
    struct hostent* server = gethostbyname("ntp.aliyun.com");
    if (server == NULL) {
        lstrcpyW(g_StatusText, L"域名解析失败！");
        closesocket(sock);
        WSACleanup();
        return FALSE;
    }

    // 配置目标地址结构体
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    memcpy(&server_addr.sin_addr.s_addr, server->h_addr_list[0], server->h_length);
    server_addr.sin_port = htons(123); 

    // 构造一个 48 字节的空 NTP 请求包
    unsigned char packet[48] = {0};
    packet[0] = 0x1B; 

    // 发送 NTP 请求
    if (sendto(sock, (const char*)packet, sizeof(packet), 0, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        lstrcpyW(g_StatusText, L"发送请求失败！");
        closesocket(sock);
        WSACleanup();
        return FALSE;
    }

    // 接收 NTP 应答
    struct sockaddr_in from_addr;
    int from_len = sizeof(from_addr);
    if (recvfrom(sock, (char*)packet, sizeof(packet), 0, (struct sockaddr*)&from_addr, &from_len) < 0) {
        lstrcpyW(g_StatusText, L"网络超时或响应失败！");
        closesocket(sock);
        WSACleanup();
        return FALSE;
    }

    // 解析时间戳 (NTP 应答的第 40~43 字节为秒数)
    unsigned long long txTm = ((unsigned long long)packet[40] << 24) |
                              ((unsigned long long)packet[41] << 16) |
                              ((unsigned long long)packet[42] << 8)  |
                              ((unsigned long long)packet[43]);

    // 转换为 Unix 时间戳
    time_t txTm_unix = (time_t)(txTm - NTP_TIMESTAMP_DELTA);

    // 转换为本地系统时间
    struct tm* local_tm = localtime(&txTm_unix);
    if (local_tm == NULL) {
        lstrcpyW(g_StatusText, L"时间转换失败！");
        closesocket(sock);
        WSACleanup();
        return FALSE;
    }

    SYSTEMTIME st;
    st.wYear         = local_tm->tm_year + 1900;
    st.wMonth        = local_tm->tm_mon + 1;
    st.wDayOfWeek    = local_tm->tm_wday;
    st.wDay          = local_tm->tm_mday;
    st.wHour         = local_tm->tm_hour;
    st.wMinute       = local_tm->tm_min;
    st.wSecond       = local_tm->tm_sec;
    st.wMilliseconds = 0;

    // 设置系统时间 (需要管理员权限)
    if (SetLocalTime(&st)) {
        wsprintfW(g_StatusText, L"同步成功！\n%04d-%02d-%02d %02d:%02d:%02d", 
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        closesocket(sock);
        WSACleanup();
        return TRUE;
    } else {
        if (GetLastError() == ERROR_PRIVILEGE_NOT_HELD) {
            lstrcpyW(g_StatusText, L"同步失败：权限不足，请右键管理员运行！");
        } else {
            lstrcpyW(g_StatusText, L"设置系统时间失败！");
        }
        closesocket(sock);
        WSACleanup();
        return FALSE;
    }
}

// 窗口回调函数
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE: {
            CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)SyncTime, NULL, 0, NULL);
            SetTimer(hwnd, 1, 1000, NULL);
            return 0;
        }
        case WM_TIMER: {
            InvalidateRect(hwnd, NULL, TRUE); 
            return 0;
        }
        case WM_DESTROY: {
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            SetBkMode(hdc, TRANSPARENT);
            
            HFONT hFont = CreateFontW(17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, 
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, 
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei");
            SelectObject(hdc, hFont);

            RECT rect;
            GetClientRect(hwnd, &rect);
            DrawTextW(hdc, g_StatusText, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            
            DeleteObject(hFont);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

// 程序入口
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"TimeSyncApp";

    WNDCLASSW wc = {0};
    wc.lpfnWndProc   = WindowProc;
    wc.hInstance     = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); 
    
    wc.hIcon         = LoadIconW(hInstance, MAKEINTRESOURCEW(101));

    if (!RegisterClassW(&wc)) return 0;

    // ==========================================
    // 【修改软件尺寸请改这里】
    // ==========================================
    int windowWidth  = 220;  // 软件的宽度
    int windowHeight = 110;  // 软件的高度

    // 获取当前屏幕分辨率
    int screenWidth  = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    
    // 计算居中显示的 X 和 Y 坐标
    int posX = (screenWidth - windowWidth) / 2;
    int posY = (screenHeight - windowHeight) / 2;

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"Time", 
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        posX, posY, windowWidth, windowHeight,  // 使用计算好的坐标和自定义尺寸
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) return 0;

    HICON hIconBig = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON hIconSmall = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);

    if (hIconBig)   SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
    if (hIconSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {0};
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}