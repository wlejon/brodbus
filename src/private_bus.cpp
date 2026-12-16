#include "brodbus/private_bus.h"

#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#if defined(__linux__)
#include <sys/prctl.h>
#include <sys/syscall.h>
#endif

#include <utility>

namespace brodbus {

#if defined(__linux__)

bool PrivateBus::start() {
    int pipe_fds[2];
    if (pipe2(pipe_fds, O_CLOEXEC) != 0) return false;

    const std::string addr_arg = base_address_.empty() ? std::string() : ("--address=" + base_address_);
    const char* addr_cstr = addr_arg.empty() ? nullptr : addr_arg.c_str();
    const long max_fd = sysconf(_SC_OPEN_MAX);
    const int fd_limit = (max_fd > 3 && max_fd <= 65536) ? static_cast<int>(max_fd) : 65536;

    pid_t p = fork();
    if (p == 0) {
        close(pipe_fds[0]);
        if (pipe_fds[1] != STDOUT_FILENO) {
            dup2(pipe_fds[1], STDOUT_FILENO);
            close(pipe_fds[1]);
        } else {
            int flags = fcntl(STDOUT_FILENO, F_GETFD);
            if (flags >= 0) fcntl(STDOUT_FILENO, F_SETFD, flags & ~FD_CLOEXEC);
        }

        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            if (devnull != STDIN_FILENO) dup2(devnull, STDIN_FILENO);
            if (devnull != STDERR_FILENO) dup2(devnull, STDERR_FILENO);
            if (devnull > 2) close(devnull);
        }

#ifdef SYS_close_range
        if (syscall(SYS_close_range, 3u, ~0u, 0u) != 0)
#endif
        {
            for (int fd = 3; fd < fd_limit; ++fd) {
                close(fd);
            }
        }

        prctl(PR_SET_PDEATHSIG, SIGTERM);

        if (addr_cstr) {
            execlp("dbus-daemon", "dbus-daemon", "--session", addr_cstr, "--nofork", "--nopidfile",
                   "--print-address=1", static_cast<char*>(nullptr));
        } else {
            execlp("dbus-daemon", "dbus-daemon", "--session", "--nofork", "--nopidfile",
                   "--print-address=1", static_cast<char*>(nullptr));
        }
        _exit(127);
    }

    close(pipe_fds[1]);
    if (p < 0) {
        close(pipe_fds[0]);
        return false;
    }

    pid_ = p;
    std::string line;
    char buf[512];
    for (;;) {
        ssize_t n = read(pipe_fds[0], buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (n == 0) break;
        line.append(buf, static_cast<size_t>(n));
        if (line.find('\n') != std::string::npos || line.size() >= 1024) break;
    }
    close(pipe_fds[0]);
    if (!line.empty()) {
        auto nl = line.find('\n');
        if (nl != std::string::npos) line.resize(nl);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
            line.pop_back();
        }
        address_ = line;
        if (base_address_.empty()) {
            auto pos = address_.find(",guid=");
            base_address_ = (pos != std::string::npos) ? address_.substr(0, pos) : address_;
        }
        return !address_.empty();
    } else {
        stop();
        return false;
    }
}

PrivateBus::PrivateBus(const std::string& address) : base_address_(address) {
    start();
}

PrivateBus::~PrivateBus() {
    stop();
}

PrivateBus::PrivateBus(PrivateBus&& other) noexcept
    : base_address_(std::move(other.base_address_)), address_(std::move(other.address_)), pid_(other.pid_) {
    other.pid_ = -1;
}

PrivateBus& PrivateBus::operator=(PrivateBus&& other) noexcept {
    if (this != &other) {
        stop();
        base_address_ = std::move(other.base_address_);
        address_ = std::move(other.address_);
        pid_ = other.pid_;
        other.pid_ = -1;
    }
    return *this;
}

void PrivateBus::stop() {
    if (pid_ > 0) {
        kill(pid_, SIGTERM);
        int status = 0;
        bool reaped = false;
        for (int i = 0; i < 100; ++i) {
            pid_t r = waitpid(pid_, &status, WNOHANG);
            if (r == pid_ || (r < 0 && errno != EINTR)) {
                reaped = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (!reaped) {
            kill(pid_, SIGKILL);
            while (waitpid(pid_, &status, 0) < 0 && errno == EINTR) {}
        }
        pid_ = -1;
        address_.clear();
    }
}

bool PrivateBus::restart() {
    stop();
    if (base_address_.rfind("unix:path=", 0) == 0) {
        std::string path = base_address_.substr(10);
        auto comma = path.find(',');
        if (comma != std::string::npos) path = path.substr(0, comma);
        ::unlink(path.c_str());
    }
    return start();
}

#endif  // __linux__

}  // namespace brodbus
