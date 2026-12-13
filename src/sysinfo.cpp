#include "sysinfo.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <sys/statvfs.h>
#include <unistd.h>
#include <filesystem>
#include <algorithm>
#include <cstdio>
#include <cctype>

namespace fs = std::filesystem;

SystemMonitor::SystemMonitor() {
    num_cpus_ = sysconf(_SC_NPROCESSORS_ONLN);
    if (num_cpus_ < 1) num_cpus_ = 1;

    prev_cpu_ = readCpuStats();
    prev_total_cpu_ticks_ = prev_cpu_.total();
    prev_net_ = readNetStats();

    
    getProcesses(false);
}

CpuStats SystemMonitor::readCpuStats() {
    std::ifstream file("/proc/stat");
    std::string line;
    CpuStats stats;

    if (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string cpu_label;
        iss >> cpu_label >> stats.user >> stats.nice >> stats.system >> stats.idle
            >> stats.iowait >> stats.irq >> stats.softirq >> stats.steal;
    }
    return stats;
}

double SystemMonitor::getCpuUsage() {
    CpuStats curr = readCpuStats();
    uint64_t total_diff = curr.total() - prev_cpu_.total();
    uint64_t active_diff = curr.active() - prev_cpu_.active();
    prev_cpu_ = curr;

    if (total_diff == 0) return 0.0;
    return (static_cast<double>(active_diff) / total_diff) * 100.0;
}

MemInfo SystemMonitor::getMemInfo() {
    std::ifstream file("/proc/meminfo");
    std::string line, key;
    uint64_t value;
    std::string unit;
    MemInfo info;

    while (std::getline(file, line)) {
        std::istringstream iss(line);
        iss >> key >> value >> unit;
        if (key == "MemTotal:") info.total_kb = value;
        else if (key == "MemAvailable:") info.available_kb = value;
    }

    if (info.total_kb > 0) {
        info.used_kb = info.total_kb - info.available_kb;
        info.usage_percent = (static_cast<double>(info.used_kb) / info.total_kb) * 100.0;
    }
    return info;
}

std::vector<DiskInfo> SystemMonitor::getDisksInfo() {
    std::vector<DiskInfo> disks;
    std::ifstream mounts("/proc/mounts");
    std::string line;

    while (std::getline(mounts, line)) {
        std::istringstream iss(line);
        std::string device, mount_point, fs_type;
        iss >> device >> mount_point >> fs_type;

        if (device.find("/dev/") != 0 || device.find("/dev/loop") == 0) continue;

        bool exists = false;
        for (const auto& d : disks) {
            if (d.mount_point == mount_point) { exists = true; break; }
        }
        if (exists) continue;

        struct statvfs stat;
        if (statvfs(mount_point.c_str(), &stat) == 0) {
            uint64_t total = stat.f_blocks * stat.f_frsize;
            uint64_t free = stat.f_bfree * stat.f_frsize;
            uint64_t available = stat.f_bavail * stat.f_frsize;

            if (total == 0) continue;

            uint64_t used = total - free;
            DiskInfo info;
            info.mount_point = mount_point;
            info.total_bytes = total;
            info.used_bytes = used;
            info.usage_percent = (static_cast<double>(used) / (used + available)) * 100.0;
            disks.push_back(info);
        }
    }
    return disks;
}

std::vector<std::pair<std::string, NetStats>> SystemMonitor::readNetStats() {
    std::vector<std::pair<std::string, NetStats>> result;
    std::ifstream file("/proc/net/dev");
    std::string line;

    std::getline(file, line);
    std::getline(file, line);

    while (std::getline(file, line)) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;

        std::string iface = line.substr(0, colon);
        iface.erase(std::remove_if(iface.begin(), iface.end(), ::isspace), iface.end());

        if (iface == "lo") continue;

        std::istringstream iss(line.substr(colon + 1));
        NetStats stats;
        uint64_t dummy;
        iss >> stats.rx_bytes >> dummy >> dummy >> dummy >> dummy >> dummy >> dummy >> dummy >> stats.tx_bytes;
        result.push_back({iface, stats});
    }
    return result;
}

std::vector<NetSpeed> SystemMonitor::getNetSpeed(double delta_seconds) {
    auto curr_net = readNetStats();
    std::vector<NetSpeed> speeds;

    if (delta_seconds <= 0.0) return speeds;

    for (const auto& [iface, curr_stats] : curr_net) {
        for (const auto& [prev_iface, prev_stats] : prev_net_) {
            if (iface == prev_iface) {
                NetSpeed spd;
                spd.interface = iface;
                spd.rx_kbps = ((curr_stats.rx_bytes - prev_stats.rx_bytes) / 1024.0) / delta_seconds;
                spd.tx_kbps = ((curr_stats.tx_bytes - prev_stats.tx_bytes) / 1024.0) / delta_seconds;
                speeds.push_back(spd);
                break;
            }
        }
    }

    prev_net_ = curr_net;
    return speeds;
}

std::string SystemMonitor::getUptime() {
    std::ifstream file("/proc/uptime");
    double uptime_sec = 0.0;
    file >> uptime_sec;

    int total_sec = static_cast<int>(uptime_sec);
    int days = total_sec / 86400;
    int hours = (total_sec % 86400) / 3600;
    int mins = (total_sec % 3600) / 60;

    char buf[64];
    if (days > 0)
        snprintf(buf, sizeof(buf), "%dd %02dh %02dm", days, hours, mins);
    else
        snprintf(buf, sizeof(buf), "%02dh %02dm", hours, mins);
    return std::string(buf);
}

std::vector<ProcessInfo> SystemMonitor::getProcesses(bool sort_by_mem) {
    std::vector<ProcessInfo> procs;
    std::unordered_map<int, uint64_t> curr_proc_ticks;

    CpuStats curr_cpu = readCpuStats();
    uint64_t curr_total_ticks = curr_cpu.total();
    uint64_t total_tick_diff = (curr_total_ticks > prev_total_cpu_ticks_)
                                   ? (curr_total_ticks - prev_total_cpu_ticks_) : 1;
    prev_total_cpu_ticks_ = curr_total_ticks;

    uint64_t total_mem_kb = getMemInfo().total_kb;
    if (total_mem_kb == 0) total_mem_kb = 1;

    long page_size_kb = sysconf(_SC_PAGESIZE) / 1024;

    for (const auto& entry : fs::directory_iterator("/proc")) {
        if (!entry.is_directory()) continue;

        std::string filename = entry.path().filename().string();
        if (!std::all_of(filename.begin(), filename.end(), ::isdigit)) continue;

        int pid = std::stoi(filename);
        std::ifstream stat_file(entry.path() / "stat");
        std::string line;
        if (!std::getline(stat_file, line)) continue;

        size_t lparen = line.find('(');
        size_t rparen = line.rfind(')');
        if (lparen == std::string::npos || rparen == std::string::npos || rparen <= lparen) continue;

        ProcessInfo p;
        p.pid = pid;
        p.name = line.substr(lparen + 1, rparen - lparen - 1);

        std::istringstream iss(line.substr(rparen + 2));
        iss >> p.state;

        
        uint64_t dummy;
        for (int i = 0; i < 10; ++i) iss >> dummy;

        
        uint64_t utime = 0, stime = 0;
        iss >> utime >> stime;
        uint64_t proc_ticks = utime + stime;
        curr_proc_ticks[pid] = proc_ticks;

        
        for (int i = 0; i < 8; ++i) iss >> dummy;

        
        uint64_t rss_pages = 0;
        iss >> rss_pages;
        p.mem_rss_kb = rss_pages * page_size_kb;
        p.mem_percent = (static_cast<double>(p.mem_rss_kb) / total_mem_kb) * 100.0;

        
        auto it = prev_proc_ticks_.find(pid);
        if (it != prev_proc_ticks_.end() && proc_ticks >= it->second) {
            uint64_t proc_diff = proc_ticks - it->second;
            p.cpu_percent = (static_cast<double>(proc_diff) / total_tick_diff) * 100.0 * num_cpus_;
        }

        procs.push_back(p);
    }

    prev_proc_ticks_ = std::move(curr_proc_ticks);

    if (sort_by_mem) {
        std::sort(procs.begin(), procs.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
            return a.mem_rss_kb > b.mem_rss_kb;
        });
    } else {
        std::sort(procs.begin(), procs.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
            return a.cpu_percent > b.cpu_percent;
        });
    }

    return procs;
}