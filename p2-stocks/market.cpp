// Project Identifier: 0E04A31E0D60C01986ACB20081C9D8722A2619B6
#include <algorithm>
#include <cstdint>
#include <getopt.h>
#include <iostream>
#include <queue>
#include <string>
#include <vector>
#include <cstdlib>
#include "P2random.hpp"
using namespace std;

struct Options {
    bool verbose = false, median = false, traderInfo = false, timeTravelers = false;
};

struct Order {
    uint32_t timestamp, trader, stock, price;
    mutable uint32_t quantity;
    uint32_t id;
};

struct SellComp { bool operator()(const Order &a, const Order &b) const {
    if (a.price != b.price) {
        return a.price > b.price;
    }
    return a.id > b.id;
}};

struct BuyComp { bool operator()(const Order &a, const Order &b) const {
    if (a.price != b.price) {
        return a.price < b.price;
    }
    return a.id > b.id;
}};

class Median {

};

struct TimeTraveler {

};

struct Stock {
    priority_queue<Order, vector<Order>, BuyComp> buys;
    priority_queue<Order, vector<Order>, SellComp> sells;
    Median median;
    TimeTraveler tt;
};

struct Trader { 
    uint32_t bought = 0, sold = 0; 
    int64_t net = 0;
};

class Market {
    vector<Stock> stocks;
    vector<Trader> traders;
    Options opts;
    uint32_t currentTimestamp = 0, tradesCompleted = 0,nextId = 0;

public: 
    Market(uint32_t numTraders, uint32_t numStocks, const Options &o)
        : stocks(numStocks), traders(numTraders), opts(o) {}

    void processOrders(istream &in) {
        int64_t ts, trader, stock, price, qty;
        string intent;
        char t, s, d, h;

        while (in >> ts >> intent >> t >> trader >> s >> stock >> d >> price >> h >> qty) {
            if (ts < static_cast<int64_t>(currentTimestamp)) {
                cerr << "Error: decreasing timestamp\n";
                exit(1);
            }
            if (trader < 0 || trader >= static_cast<int64_t>(traders.size())) {
                cerr << "Error: invalid trader ID\n";
                exit(1);
            }

            if (stock < 0 || stock >= static_cast<int64_t>(stocks.size())) {
                cerr << "Error: invalid stock ID\n";
                exit(1);
            }

            if (price <= 0 || qty <= 0) {
                cerr << "Error: price and quantity must be positive\n";
                exit(1);
            }
            if (static_cast<uint32_t>(ts) != currentTimestamp) {
                if (opts.median) {
                    printMedians();  
                }
                currentTimestamp = static_cast<uint32_t>(ts);
            }

            Order o;
            o.timestamp = static_cast<uint32_t>(ts);
            o.trader = static_cast<uint32_t>(trader);
            o.stock = static_cast<uint32_t>(stock);
            o.price = static_cast<uint32_t>(price);
            o.quantity = static_cast<uint32_t>(qty);
            o.id = nextId++;

            match(o, intent == "BUY");
        }
        if (opts.median) {
            printMedians();
        }
        printSummary();

        if (opts.traderInfo) {
            printTraderInfo();
        }

        if (opts.timeTravelers) {
            printTimeTravelers();
        }
    }

private:
    void match(Order &o, bool isBuy) {
        if (isBuy) {
            stocks[o.stock].buys.push(o);
        } else {
            stocks[o.stock].sells.push(o);
        }

    }

    void recordTrade(uint32_t buyer, uint32_t seller, uint32_t quantity, uint32_t price, uint32_t stock) {
        ++tradesCompleted;;
        int64_t value = static_cast<int64_t>(price) * static_cast<int64_t>(quantity);
        traders[buyer].bought += quantity;
        traders[buyer].net -= value;
        traders[seller].sold += quantity;
        traders[seller].net += value;

        if (opts.verbose) {
            cout << "Trader " << buyer << " purchased " << quantity 
                 << " shares of Stock " << stock << " from Trader " << seller   
                 << " for $" << price << "/share\n";
        }
    }

    void printMedians() const {

    }

    void printSummary() const {
        cout << "---End of Day---\n"
             << "Trades Completed: " << tradesCompleted << '\n';
    }

    void printTraderInfo() const {

    }

    void printTimeTravelers() const {

    }
};

static void printHelp(const char *prog) {
    cout << "Usage: " << prog << " [-v] [-m] [-i] [-t] < input\n"
        << " -v, --verbose         print each trade\n"
        << " -m, --median          print median match prices\n"
        << " -i, --trader_info     print per-trader summary\n"
        << " -t, --time_travelers  print best hypothetical trades\n"
        << " -h, --help            show this message\n";
}

int main(int argc, char **argv) {
    ios_base::sync_with_stdio(false);

    Options opts;
    static option longOpts[] = {
        {"help", no_argument, nullptr, 'h'},
        {"verbose", no_argument, nullptr, 'v'},
        {"median", no_argument, nullptr, 'm'},
        {"trader_info", no_argument, nullptr, 'i'},
        {"time_travelers", no_argument, nullptr, 't'},
        {nullptr, 0, nullptr, '\0'}

    };
    int c;
    while ((c = getopt_long(argc, argv, "hvmit", longOpts, nullptr)) != -1) {
        switch(c) {
            case 'h': printHelp(argv[0]); return 0;
            case 'v': opts.verbose = true; break;
            case 'm': opts.median = true; break;
            case 'i': opts.traderInfo = true; break;
            case 't': opts.timeTravelers = true; break;
            default:   return 1;
        }
    }

    string junk, mode;
    uint32_t numTraders, numStocks;
    getline(cin, junk);
    cin >> junk >> mode;
    cin >> junk >> numTraders;
    cin >> junk >> numStocks;

    P2random::GenStream gen;
    if (mode == "PR") {
        uint32_t seed, numOrders, rate;
        cin >> junk >> seed;
        cin >> junk >> numOrders;
        cin >> junk >> rate;
        gen.init(seed, numTraders, numStocks, numOrders, rate);
    }

    cout << "Processing orders...\n";
    Market market(numTraders, numStocks, opts);
    if (mode == "PR") {
        market.processOrders(gen);
    } else {
        market.processOrders(cin);
    }
    return 0;

}