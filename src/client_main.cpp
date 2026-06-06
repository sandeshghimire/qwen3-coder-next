#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>
#include <csignal>
#include <getopt.h>

#include "kvstore/client.h"

static std::atomic<bool> g_running(true);

static void signalHandler(int signum) {
    (void)signum;
    g_running = false;
}

static void printUsage(const char* program) {
    std::cout << "Usage: " << program << " <command> [options]\n\n"
              << "Commands:\n"
              << "  get <key>                    Get value for key (Unary)\n"
              << "  set <key> <value>            Set key-value (Unary)\n"
              << "  del <key>                    Delete key (Unary)\n"
              << "  publish <topic> <message>    Publish message to topic (Unary)\n"
              << "  subscribe <topic>            Subscribe to topic (Server Streaming)\n"
              << "  bulkset <file>               Bulk set from file (Client Streaming)\n"
              << "  session                      Bidirectional session (Bidirectional Streaming)\n"
              << "  help                         Show this help message\n\n"
              << "Options:\n"
              << "  -h, --host <host>    Server host (default: localhost)\n"
              << "  -p, --port <port>    Server port (default: 50051)\n"
              << "  -v, --verbose        Verbose output\n";
}

static void cmdGet(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: get <key>\n";
        return;
    }
    
    std::string key = args[1];
    std::string value;
    
    if (client.get(key, value)) {
        std::cout << "Value: " << value << std::endl;
    } else {
        std::cout << "Key not found: " << key << std::endl;
    }
}

static void cmdSet(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 3) {
        std::cerr << "Usage: set <key> <value>\n";
        return;
    }
    
    std::string key = args[1];
    std::string value = args[2];
    
    if (client.set(key, value)) {
        std::cout << "OK\n";
    } else {
        std::cerr << "Failed to set key\n";
    }
}

static void cmdDel(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: del <key>\n";
        return;
    }
    
    std::string key = args[1];
    
    if (client.del(key)) {
        std::cout << "OK\n";
    } else {
        std::cout << "Key not found: " << key << std::endl;
    }
}

static void cmdPublish(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 3) {
        std::cerr << "Usage: publish <topic> <message>\n";
        return;
    }
    
    std::string topic = args[1];
    std::string message = args[2];
    
    client.publish(topic, message);
}

static void cmdSubscribe(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: subscribe <topic>\n";
        return;
    }
    
    std::string topic = args[1];
    
    std::cout << "Subscribing to topic: " << topic << std::endl;
    std::cout << "Press Ctrl+C to stop.\n";
    
    client.subscribe(topic, [](const kvstore::SubscriptionUpdate& update) {
        std::cout << "[" << update.topic() << "] " << update.message() 
                  << " (ts: " << update.timestamp() << ")" << std::endl;
    }, g_running);
}

static void cmdBulkSet(kvstore::Client& client, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: bulkset <file>\n";
        return;
    }
    
    std::string filename = args[1];
    std::ifstream file(filename);
    
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return;
    }
    
    std::vector<std::pair<std::string, std::string>> items;
    std::string line;
    
    while (std::getline(file, line)) {
        // Parse "key=value" format
        size_t pos = line.find('=');
        if (pos != std::string::npos) {
            items.emplace_back(line.substr(0, pos), line.substr(pos + 1));
        }
    }
    
    int total, successful, failed;
    if (client.bulkSet(items, total, successful, failed)) {
        std::cout << "BulkSet complete: " << successful << "/" << total 
                  << " successful, " << failed << " failed\n";
    } else {
        std::cerr << "BulkSet failed\n";
    }
}

static void cmdSession(kvstore::Client& client, const std::vector<std::string>& args) {
    (void)args; // Unused
    
    std::cout << "Starting bidirectional session...\n";
    std::cout << "Commands:\n";
    std::cout << "  sub <topic>    - Subscribe to topic\n";
    std::cout << "  unsub <topic>  - Unsubscribe from topic\n";
    std::cout << "  set <k> <v>    - Set key-value\n";
    std::cout << "  get <key>      - Get value\n";
    std::cout << "  quit           - Exit session\n\n";
    
    std::atomic<bool> running(true);
    
    // Start session in background
    std::thread session_thread([&client, &running]() {
        client.session([&running](const kvstore::SessionResponse& response) {
            if (response.has_get_response()) {
                const auto& get_resp = response.get_response();
                if (get_resp.found()) {
                    std::cout << "GET: " << get_resp.value() << std::endl;
                } else {
                    std::cout << "GET: not found" << std::endl;
                }
            } else if (response.has_set_response()) {
                std::cout << "SET: " << (response.set_response().success() ? "OK" : "FAIL") << std::endl;
            } else if (response.has_error()) {
                std::cout << "ERROR: " << response.error() << std::endl;
            }
        }, running);
    });
    
    // Read commands from stdin
    std::string line;
    while (running && std::getline(std::cin, line)) {
        if (line == "quit" || line == "exit") {
            running = false;
            break;
        }
        
        // Simple parsing
        if (line.substr(0, 4) == "sub ") {
            // Not fully implemented in this simplified version
            std::cout << "Subscribe command (use Subscribe RPC for full functionality)\n";
        } else if (line.substr(0, 5) == "unsub ") {
            std::cout << "Unsubscribe command (use Subscribe RPC for full functionality)\n";
        } else if (line.substr(0, 4) == "set ") {
            // Parse "set key value"
            size_t first = line.find(' ', 4);
            if (first != std::string::npos) {
                std::string key = line.substr(4, first - 4);
                std::string value = line.substr(first + 1);
                client.set(key, value);
            }
        } else if (line.substr(0, 4) == "get ") {
            std::string key = line.substr(4);
            std::string value;
            if (client.get(key, value)) {
                std::cout << value << std::endl;
            } else {
                std::cout << "not found" << std::endl;
            }
        }
    }
    
    running = false;
    if (session_thread.joinable()) {
        session_thread.join();
    }
}

int main(int argc, char** argv) {
    std::string host = "localhost";
    int port = 50051;
    bool verbose = false;
    
    // Parse global options
    static struct option long_options[] = {
        {"host", required_argument, 0, 'h'},
        {"port", required_argument, 0, 'p'},
        {"verbose", no_argument, 0, 'v'},
        {"help", no_argument, 0, '?'},
        {0, 0, 0, 0}
    };
    
    int opt;
    int long_index = 0;
    
    while ((opt = getopt_long(argc, argv, "h:p:v", long_options, &long_index)) != -1) {
        switch (opt) {
            case 'h':
                host = optarg;
                break;
            case 'p':
                port = std::stoi(optarg);
                break;
            case 'v':
                verbose = true;
                break;
            case '?':
                printUsage(argv[0]);
                return 0;
        }
    }
    
    // Set up signal handler
    struct sigaction sa;
    sa.sa_handler = signalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    
    // Create client
    kvstore::Client client(host, port);
    
    if (!client.isConnected()) {
        std::cerr << "Failed to connect to server at " << host << ":" << port << std::endl;
        return 1;
    }
    
    if (verbose) {
        std::cout << "Connected to " << host << ":" << port << std::endl;
    }
    
    // Parse command
    if (optind >= argc) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string command = argv[optind];
    std::vector<std::string> args(argv + optind, argv + argc);
    
    if (command == "help" || command == "--help" || command == "-h") {
        printUsage(argv[0]);
        return 0;
    } else if (command == "get") {
        cmdGet(client, args);
    } else if (command == "set") {
        cmdSet(client, args);
    } else if (command == "del") {
        cmdDel(client, args);
    } else if (command == "publish") {
        cmdPublish(client, args);
    } else if (command == "subscribe") {
        cmdSubscribe(client, args);
    } else if (command == "bulkset") {
        cmdBulkSet(client, args);
    } else if (command == "session") {
        cmdSession(client, args);
    } else {
        std::cerr << "Unknown command: " << command << std::endl;
        printUsage(argv[0]);
        return 1;
    }
    
    return 0;
}
