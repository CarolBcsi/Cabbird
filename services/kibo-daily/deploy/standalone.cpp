// One Linux container for a small, single-volume installation. PostgreSQL
// listens only on loopback. The HTTP worker never receives the database
// administrator's identity, data directory or signing key.
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
namespace fs = std::filesystem;
struct Account { uid_t uid; gid_t gid; };
constexpr Account app{65532, 65532};
constexpr char volume[] = "/var/lib/kibo";
constexpr char data[] = "/var/lib/kibo/data";
constexpr char temporary[] = "/var/lib/kibo/initializing";
constexpr char socketDir[] = "/run/kibo-db";
constexpr char clientDir[] = "/run/kibo";
volatile sig_atomic_t stopping{};

void Check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

bool Mounted() {
    std::ifstream mounts("/proc/self/mountinfo");
    for (std::string line; std::getline(mounts, line);) {
        std::istringstream fields(line);
        std::string id, parent, device, root, target;
        if (fields >> id >> parent >> device >> root >> target && target == volume) return true;
    }
    return false;
}

void Private(const fs::path& path, Account owner, mode_t mode) {
    Check(!fs::is_symlink(path) && ::chown(path.c_str(), owner.uid, owner.gid) == 0 &&
          ::chmod(path.c_str(), mode) == 0, "could not assign file permissions");
}

void Directory(const fs::path& path, Account owner) {
    fs::create_directory(path);
    Private(path, owner, 0700);
}

using Args = std::initializer_list<const char*>;
pid_t Launch(Account who, Args args) {
    std::vector<char*> argv;
    for (const auto a : args) argv.push_back(const_cast<char*>(a));
    argv.push_back(nullptr);
    const pid_t pid = ::fork();
    Check(pid >= 0, "could not start child");
    if (!pid) {
        ::signal(SIGTERM, SIG_DFL);
        ::signal(SIGINT, SIG_DFL);
        sigset_t empty;
        sigemptyset(&empty);
        sigprocmask(SIG_SETMASK, &empty, nullptr);
        if (::setgroups(0, nullptr) || ::setgid(who.gid) || ::setuid(who.uid)) ::_exit(126);
        ::execvp(argv[0], argv.data());
        ::_exit(127);
    }
    return pid;
}

int Wait(pid_t child) {
    int result{};
    while (::waitpid(child, &result, 0) < 0) Check(errno == EINTR, "waiting for child failed");
    return WIFEXITED(result) ? WEXITSTATUS(result) : 1;
}

void Run(Account who, Args args) {
    Check(!stopping && Wait(Launch(who, args)) == 0, *args.begin());
}

void Install(Account pg) {
    Check(!std::getenv("DATABASE_URL") && !std::getenv("DATABASE_CA_PEM") && !std::getenv("DATABASE_PASSWORD"),
          "choose the external image when using a managed database");
    Check(Mounted(), "mount the persistent volume at /var/lib/kibo before starting");
    // Keep the mount root owned by root. The database can traverse it and
    // write its own cluster, never the client's credentials or executables.
    Private(volume, {0, 0}, 0711);
    Directory(socketDir, pg);
    Directory(clientDir, app);
    Directory("/var/lib/kibo/labels", app);
    if (!fs::exists(data)) {
        // Rename only a fully initialized cluster. Never silently replace
        // an existing cluster, even if its version or secret is unreadable.
        Check(!fs::exists(temporary), "inspect incomplete initialization on the volume");
        Directory(temporary, pg);
        Run(pg, {"initdb", "-D", temporary, "-U", "postgres", "--auth-local=peer",
                 "--auth-host=scram-sha-256", "--data-checksums", "--encoding=UTF8",
                 "--locale=C.UTF-8", "--wal-segsize=4", "--no-instructions"});
        Run(pg, {"openssl", "rand", "-hex", "-out", "/var/lib/kibo/initializing/app-password", "32"});
        fs::rename(temporary, data);
    }
    Check(!fs::is_symlink(data) && fs::is_directory(data), "invalid database directory");
    std::string version;
    Check((std::ifstream(fs::path(data) / "PG_VERSION") >> version) && version == "17",
          "export the original cluster before changing PostgreSQL major version");
    // A new local certificate on each boot is trusted by this worker alone.
    Run(pg, {"openssl", "req", "-new", "-x509", "-newkey", "rsa:2048", "-noenc",
             "-days", "1825", "-subj", "/CN=localhost", "-addext", "subjectAltName=IP:127.0.0.1",
             "-keyout", "/run/kibo-db/server.key", "-out", "/run/kibo-db/server.crt"});
    const auto copy = [](const fs::path& from, const fs::path& to, Account owner) {
        Check(fs::is_regular_file(from) && !fs::is_symlink(from) && !fs::is_symlink(to),
              "missing or invalid database credential");
        fs::copy_file(from, to, fs::copy_options::overwrite_existing);
        Private(to, owner, 0600);
    };
    const auto password = fs::path(data) / "app-password";
    Check(fs::file_size(password) == 65, "invalid local credential");
    copy(password, "/run/kibo-db/app-password", pg);
    copy(password, "/run/kibo/password", app);
    copy("/run/kibo-db/server.crt", "/run/kibo/root.crt", app);
}

// Reap and stop both children even when the other dies during startup.
struct Process {
    pid_t id;
    int stopSignal;

    bool Running() {
        if (id <= 0) return false;
        int status{};
        if (::waitpid(id, &status, WNOHANG) == id) id = 0;
        return id > 0;
    }

    ~Process() {
        if (!Running()) return;
        ::kill(id, stopSignal);
        while (::waitpid(id, nullptr, 0) < 0 && errno == EINTR) {}
    }
};

int Serve(Account pg) {
    Process database{Launch(pg, {"postgres", "-D", data, "-h", "127.0.0.1", "-k", socketDir,
        "-c", "config_file=/app/standalone.conf"}), SIGINT};
    for (int i = 0;; ++i) {
        Check(i < 180 && !stopping && database.Running(), "local database did not start");
        if (Wait(Launch(pg, {"pg_isready", "-q", "-h", socketDir, "-U", "postgres",
                            "-d", "postgres", "-t", "1"})) == 0) break;
        ::usleep(250000);
    }
    const auto* view = std::getenv("KIBO_DEMO");
    const std::string mode = view ? view : "off";
    const bool demo = mode == "load" || mode == "show";
    Check(demo || mode == "off" || mode == "remove", "invalid KIBO_DEMO setting");
    Run(pg, {"psql", "-X", "-w", "-q", "-h", socketDir, "-U", "postgres", "-d", "postgres",
             "-v", "ON_ERROR_STOP=1", "-v", demo ? "demo=true" : "demo=false",
             "-v", mode == "remove" ? "remove_demo=true" : "remove_demo=false", "-f", "/app/standalone.sql"});
    if (demo)
        Check(!::setenv("KIBO_DEMO_URL", "postgresql://kibo_service@127.0.0.1:5432/kibo_demo", 1),
              "cannot configure the preview database");
    // libpq also looks for a client certificate under HOME. After the UID
    // change it must not try to inspect the root account's private directory.
    Check(!::setenv("HOME", clientDir, 1) &&
          !::setenv("KIBO_GUIDE_CACHE", "/var/lib/kibo/labels/catalog.json", 1) &&
          !::setenv("DATABASE_URL", "postgresql://kibo_service@127.0.0.1:5432/kibo", 1) &&
          !::setenv("DATABASE_PASSWORD_FILE", "/run/kibo/password", 1) &&
          !::setenv("PGSSLROOTCERT", "/run/kibo/root.crt", 1), "cannot configure loopback connection");
    // Wait for stop or exit without periodic database checks or HTTP keep-alives.
    sigset_t blocked;
    sigemptyset(&blocked);
    for (int sig : {SIGCHLD, SIGINT, SIGTERM}) sigaddset(&blocked, sig);
    Check(!sigprocmask(SIG_BLOCK, &blocked, nullptr), "cannot track service lifecycle");
    Process web{Launch(app, {"/app/kibo-daily"}), SIGTERM};
    while (!stopping && database.Running() && web.Running()) {
        int sig{};
        Check(!sigwait(&blocked, &sig), "waiting for service failed");
        if (sig == SIGINT || sig == SIGTERM) return 0;
    }
    return stopping ? 0 : 1;
}
} // namespace

int main() {
    try {
        ::umask(0077);
        ::signal(SIGTERM, [](int) { stopping = 1; });
        ::signal(SIGINT, [](int) { stopping = 1; });
        const auto* entry = ::getpwnam("postgres");
        Check(entry && ::geteuid() == 0 && entry->pw_uid != 0, "missing dedicated postgres account");
        const Account pg{entry->pw_uid, entry->pw_gid};
        Install(pg);
        return Serve(pg);
    } catch (const std::exception& e) {
        if (!stopping) std::cerr << "Cannot start single-volume service: " << e.what() << '\n';
        return stopping ? 0 : 1;
    }
}
