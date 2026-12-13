#include <ncurses.h>
#include <clocale>
#include <chrono>
#include <thread>
#include <cstdio>
#include <algorithm>
#include "sysinfo.hpp"


void drawBox(int y, int x, int height, int width, const std::string& title, int border_color = 5) {
    if (height < 3 || width < 4) return;

    WINDOW* win = derwin(stdscr, height, width, y, x);
    if (!win) return;

    wattron(win, COLOR_PAIR(border_color));
    box(win, 0, 0);
    wattroff(win, COLOR_PAIR(border_color));

    if (!title.empty() && static_cast<int>(title.length() + 4) < width) {
        wattron(win, COLOR_PAIR(4) | A_BOLD);
        mvwprintw(win, 0, 2, " %s ", title.c_str());
        wattroff(win, COLOR_PAIR(4) | A_BOLD);
    }

    delwin(win);
}

void drawProgressBar(int y, int x, int width, double percent, const std::string& extra_text = "") {
    if (percent < 0.0) percent = 0.0;
    if (percent > 100.0) percent = 100.0;

    int color_pair = 1; 
    if (percent > 80.0) color_pair = 3; 
    else if (percent > 50.0) color_pair = 2; 

    int bar_width = width - 9;
    if (bar_width < 5) bar_width = 5;
    int filled = static_cast<int>((percent / 100.0) * bar_width);

    mvprintw(y, x, "[");
    attron(COLOR_PAIR(color_pair));
    for (int i = 0; i < bar_width; ++i) {
        addch(i < filled ? '|' : ' ');
    }
    attroff(COLOR_PAIR(color_pair));
    printw("] %5.1f%% %s", percent, extra_text.c_str());
}

std::string formatBytes(uint64_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit_idx = 0;
    double size = static_cast<double>(bytes);
    while (size >= 1024.0 && unit_idx < 4) {
        size /= 1024.0;
        unit_idx++;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%.1f %s", size, units[unit_idx]);
    return std::string(buf);
}

std::string formatSpeed(double kbps) {
    char buf[32];
    if (kbps >= 1024.0) {
        snprintf(buf, sizeof(buf), "%.2f MB/s", kbps / 1024.0);
    } else {
        snprintf(buf, sizeof(buf), "%.1f KB/s", kbps);
    }
    return std::string(buf);
}

int main() {
    setlocale(LC_ALL, ""); 

    initscr();
    cbreak();
    noecho();
    curs_set(0);
    timeout(1000);

    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(1, COLOR_GREEN, -1);
        init_pair(2, COLOR_YELLOW, -1);
        init_pair(3, COLOR_RED, -1);
        init_pair(4, COLOR_CYAN, -1);
        init_pair(5, COLOR_BLUE, -1); 
    }

    SystemMonitor monitor;
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    auto last_time = std::chrono::steady_clock::now();
    bool sort_by_mem = false; 

    while (true) {
        auto now = std::chrono::steady_clock::now();
        double delta_sec = std::chrono::duration<double>(now - last_time).count();
        last_time = now;

        int max_y, max_x;
        getmaxyx(stdscr, max_y, max_x);

        erase();

        if (max_x < 60 || max_y < 18) {
            mvprintw(1, 2, "Terminal too small! Resize to at least 60x18.");
            refresh();
            if (getch() == 'q') break;
            continue;
        }

        
        attron(COLOR_PAIR(4) | A_BOLD);
        mvprintw(0, 2, "TermDash");
        attroff(COLOR_PAIR(4) | A_BOLD);
        printw(" | Uptime: %s | Sort: [%c]CPU [%c]MEM | [q]Quit",
               monitor.getUptime().c_str(),
               !sort_by_mem ? '*' : ' ',
               sort_by_mem ? '*' : ' ');

        
        int sys_h = 4;
        drawBox(1, 1, sys_h, max_x - 2, "System Resources");

        int bar_w = std::min(45, max_x - 36);

        
        double cpu = monitor.getCpuUsage();
        attron(A_BOLD);
        mvprintw(2, 3, "CPU:");
        attroff(A_BOLD);
        drawProgressBar(2, 9, bar_w, cpu);

        
        MemInfo mem = monitor.getMemInfo();
        char mem_str[64];
        snprintf(mem_str, sizeof(mem_str), "(%s / %s)",
                 formatBytes(mem.used_kb * 1024).c_str(),
                 formatBytes(mem.total_kb * 1024).c_str());
        attron(A_BOLD);
        mvprintw(3, 3, "RAM:");
        attroff(A_BOLD);
        drawProgressBar(3, 9, bar_w, mem.usage_percent, mem_str);

        
        auto disks = monitor.getDisksInfo();
        auto nets = monitor.getNetSpeed(delta_sec);

        int mid_y = 1 + sys_h;
        int mid_h = std::max(4, std::min(7, static_cast<int>(std::max(disks.size(), nets.size())) + 2));
        int left_w = (max_x - 2) / 2;
        int right_w = (max_x - 2) - left_w;

        
        drawBox(mid_y, 1, mid_h, left_w, "Storage");
        int d_row = mid_y + 1;
        for (const auto& d : disks) {
            if (d_row >= mid_y + mid_h - 1) break;
            mvprintw(d_row, 3, "%-10.10s", d.mount_point.c_str());
            int d_bar_w = std::max(12, left_w - 16);
            drawProgressBar(d_row, 14, d_bar_w, d.usage_percent);
            d_row++;
        }

        
        drawBox(mid_y, 1 + left_w, mid_h, right_w, "Network");
        int n_row = mid_y + 1;
        for (const auto& n : nets) {
            if (n_row >= mid_y + mid_h - 1) break;
            mvprintw(n_row, 3 + left_w, "%-9.9s", n.interface.c_str());
            attron(COLOR_PAIR(1));
            printw("↓%-10s", formatSpeed(n.rx_kbps).c_str());
            attroff(COLOR_PAIR(1));
            attron(COLOR_PAIR(2));
            printw("↑%-10s", formatSpeed(n.tx_kbps).c_str());
            attroff(COLOR_PAIR(2));
            n_row++;
        }

        
        int proc_y = mid_y + mid_h;
        int proc_h = max_y - proc_y;
        if (proc_h >= 4) {
            std::string proc_title = sort_by_mem ? "Processes (Sorted by MEM)" : "Processes (Sorted by CPU)";
            drawBox(proc_y, 1, proc_h, max_x - 2, proc_title);

            
            attron(A_BOLD | A_UNDERLINE);
            mvprintw(proc_y + 1, 3, "%-7s %-22s %-6s %-8s %-8s %-10s",
                     "PID", "COMMAND", "STATE", "CPU%", "MEM%", "RSS");
            attroff(A_BOLD | A_UNDERLINE);

            auto procs = monitor.getProcesses(sort_by_mem);
            int p_row = proc_y + 2;
            for (const auto& p : procs) {
                if (p_row >= proc_y + proc_h - 1) break;

                
                if (p.cpu_percent > 20.0 || p.mem_percent > 15.0) attron(COLOR_PAIR(2));

                mvprintw(p_row, 3, "%-7d %-22.22s %-6c %6.1f%%  %6.1f%%  %-10s",
                         p.pid,
                         p.name.c_str(),
                         p.state,
                         p.cpu_percent,
                         p.mem_percent,
                         formatBytes(p.mem_rss_kb * 1024).c_str());

                if (p.cpu_percent > 20.0 || p.mem_percent > 15.0) attroff(COLOR_PAIR(2));
                p_row++;
            }
        }

        refresh();

        
        int ch = getch();
        if (ch == 'q' || ch == 'Q' || ch == 27) {
            break;
        } else if (ch == 'c' || ch == 'C') {
            sort_by_mem = false;
        } else if (ch == 'm' || ch == 'M') {
            sort_by_mem = true;
        }
    }

    endwin();
    return 0;
}