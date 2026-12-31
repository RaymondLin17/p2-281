// Project Identifier: 0E04A31E0D60C01986ACB20081C9D8722A2619B6
#include <algorithm>
#include <cstdint>
#include <getopt.h>
#include <iostream>
#include <queue>
#include <string>
#include <vector>
#include <cstdlib>
#include <optional>
#include <set>
#include "P2random.hpp"
using namespace std;

struct Options {
    bool verbose = false;
    bool median = false; 
    bool traderInfo = false;
    bool timeTravelers = false;
};

struct Order {
    int timestamp;
    uint32_t traderID;
    uint32_t stockID;
    int price;
    int quantity;
    int arrivalNumber; // to break ties for orders with the same price
};

struct SellComp { 
    bool operator()(const Order &a, const Order &b) const {
        if (a.price != b.price) {
            return a.price > b.price;
        }

        return a.arrivalNumber > b.arrivalNumber;
    }
};

struct BuyComp { 
    bool operator()(const Order &a, const Order &b) const {
        if (a.price != b.price) {
            return a.price < b.price;
        }
        
        return a.arrivalNumber > b.arrivalNumber;
    }
};

struct Median {
    priority_queue<int, vector<int>, less<int>> left;
    priority_queue<int, vector<int>, greater<int>> right;

    void addMatchPrice(int price) {
        if (left.empty() || price <= left.top()) {
            left.push(price);
        } else {
            right.push(price);
        }

        if (abs(static_cast<int>(left.size()) - static_cast<int>(right.size())) > 1) {
            if (left.size() > right.size()) {
                right.push(left.top());
                left.pop();
            } else {
                left.push(right.top());
                right.pop();
            }
        }
    }

    int getMedian() {
        if (left.empty()) {
            return -1;
        }

        if (left.size() ==  right.size()) {
            return (left.top() + right.top()) / 2;
        } else if (left.size() > right.size()) {
            return left.top();
        }

        return right.top();
    }
};

struct TimeTraveler {
    optional<int> runningMin;
    optional<int> runningMinTimestamp;

    int maxProfit = 0;
    optional<int> buyTimestamp;
    optional<int> buyPrice;
    optional<int> sellTimestamp;
    optional<int> sellPrice;

    void addSellOrder(int timestamp, int price) {
        if (!runningMin || price < *runningMin) {
            runningMin = price;
            runningMinTimestamp = timestamp;   
        }
    }

    void addBuyOrder(int timestamp, int price) {
        if (!runningMin) {
            return;
        }

        int profit = price - *runningMin;
        if (profit > maxProfit) {
            maxProfit = profit;
            buyTimestamp = runningMinTimestamp;
            buyPrice = runningMin;
            sellTimestamp = timestamp;
            sellPrice = price;
        }
    }
};

struct Stock {
    priority_queue<Order, vector<Order>, BuyComp> buys;
    priority_queue<Order, vector<Order>, SellComp> sells;
    Median median;
    TimeTraveler timeTraveler;
};

struct Trader { 
    int bought = 0;
    int sold = 0; 
    int netProfit = 0;
};

class Market {
    Options options;
    vector<Trader> traders;
    vector<Stock> stocks;
    set<uint32_t> tradedStocks;
    
    int currentTimestamp = 0;
    int tradesCompleted = 0;
    int arrivalNumber = 0;

public: 
    Market(const Options &options_, uint32_t numTraders, uint32_t numStocks)
        : options(options_),
          traders(numTraders),
          stocks(numStocks) {}

    void processOrders(istream &in) {
        int timestamp;
        string intent;
        char t;
        int traderID;
        char s;
        int stockID;
        char p;
        int price;
        char q;
        int quantity;

        while (in >> timestamp >> intent >> t >> traderID >> s >> stockID >> p >> price >> q >> quantity) {
            // input errors
            if (timestamp < currentTimestamp) {
                cerr << "Error: timestamps must be non-decreasing\n";
                exit(1);
            }

            if (traderID < 0 || static_cast<uint32_t>(traderID) >= traders.size()) {
                cerr << "Error: invalid trader ID\n";
                exit(1);
            }

            if (stockID < 0 || static_cast<uint32_t>(stockID) >= stocks.size()) {
                cerr << "Error: invalid stock ID\n";
                exit(1);
            }

            if (price <= 0) {
                cerr << "Error: price must be positive\n";
                exit(1);
            }

            if (quantity <= 0) {
                cerr << "Error: quantity must be positive\n";
                exit(1);
            }

            if (timestamp != currentTimestamp && options.median) {
                printMedians();
            }

            currentTimestamp = timestamp;
            Order order{timestamp, static_cast<uint32_t>(traderID), static_cast<uint32_t>(stockID), price, quantity, arrivalNumber};
            ++arrivalNumber;
            
            bool isBuy = intent[0] == 'B';
            if (isBuy) {
                stocks[static_cast<uint32_t>(stockID)].timeTraveler.addBuyOrder(timestamp, price);
            } else {
                stocks[static_cast<uint32_t>(stockID)].timeTraveler.addSellOrder(timestamp, price);
            }

            match(order, isBuy, options.verbose);
        }

        if (options.median) {
            printMedians();
        }

        printSummary();

        if (options.traderInfo) {
            printTraderInfo();
        }

        if (options.timeTravelers) {
            printTimeTravelers();
        }
    }

private:
    void match(Order &order, bool isBuy, bool verbose) {
        Stock &stock = stocks[order.stockID];
        
        if (isBuy) {
            while (order.quantity > 0 && !stock.sells.empty() && stock.sells.top().price <= order.price) {
                Order restingOrder = stock.sells.top();
                stock.sells.pop();

                int minQuantity = min(order.quantity, restingOrder.quantity);
                order.quantity -= minQuantity;
                restingOrder.quantity -= minQuantity;

                if (restingOrder.quantity > 0) {
                    stock.sells.push(restingOrder);
                }

                // record output details
                ++tradesCompleted;
                if (verbose) {
                    cout << "Trader " << order.traderID << " purchased " << minQuantity 
                         << " shares of Stock " << order.stockID << " from Trader " << restingOrder.traderID
                         << " for $" << restingOrder.price << "/share\n";
                }

                traders[order.traderID].bought += minQuantity;
                traders[order.traderID].netProfit -= restingOrder.price * minQuantity;
                traders[restingOrder.traderID].sold += minQuantity;
                traders[restingOrder.traderID].netProfit += restingOrder.price * minQuantity;

                stock.median.addMatchPrice(restingOrder.price);
                tradedStocks.emplace(order.stockID);
            }
        } else {
            while (order.quantity > 0 && !stock.buys.empty() && stock.buys.top().price >= order.price) {
                Order restingOrder = stock.buys.top();
                stock.buys.pop();

                int minQuantity = min(order.quantity, restingOrder.quantity);
                order.quantity -= minQuantity;
                restingOrder.quantity -= minQuantity;

                if (restingOrder.quantity > 0) {
                    stock.buys.push(restingOrder);
                }

                // record output details
                ++tradesCompleted;
                if (verbose) {
                    cout << "Trader " << restingOrder.traderID << " purchased " << minQuantity 
                         << " shares of Stock " << order.stockID << " from Trader " << order.traderID
                         << " for $" << restingOrder.price << "/share\n";
                }

                traders[order.traderID].sold += minQuantity;
                traders[order.traderID].netProfit += restingOrder.price * minQuantity;
                traders[restingOrder.traderID].bought += minQuantity;
                traders[restingOrder.traderID].netProfit -= restingOrder.price * minQuantity;

                stock.median.addMatchPrice(restingOrder.price);
                tradedStocks.emplace(order.stockID);
            }
        }

        if (order.quantity > 0) {
            if (isBuy) {
                stock.buys.push(order);
            } else {
                stock.sells.push(order);
            }
        }
    }
    
    void printMedians() {
        for (size_t i : tradedStocks) {
            int median_price = stocks[i].median.getMedian();
            if (median_price != -1) {
                cout << "Median match price of Stock " << i << " at time " 
                     << currentTimestamp << " is $" << median_price << "\n";
            }
        }
    }

    void printSummary() const {
        cout << "---End of Day---\n"
             << "Trades Completed: " << tradesCompleted << '\n';
    }

    void printTraderInfo() const {
        cout << "---Trader Info---\n";
        for (size_t i = 0; i < traders.size(); ++i) {
            cout << "Trader " << i << " bought " << traders[i].bought << " and sold " << traders[i].sold 
                 << " for a net transfer of $" << traders[i].netProfit << "\n";
        }
    }

    void printTimeTravelers() const {
        cout << "---Time Travelers---\n";
        for (size_t i = 0; i < stocks.size(); ++i) {
            if (stocks[i].timeTraveler.maxProfit == 0) {
                cout << "A time traveler could not make a profit on Stock " << i << "\n";
            } else {
                cout << "A time traveler would buy Stock " << i << " at time " << *stocks[i].timeTraveler.buyTimestamp 
                     << " for $" << *stocks[i].timeTraveler.buyPrice << " and sell it at time " << *stocks[i].timeTraveler.sellTimestamp
                     << " for $" << *stocks[i].timeTraveler.sellPrice << "\n";
            }
        }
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
    cin.tie(nullptr);

    Options options;

    static struct option longOpts[] = {
        {"help", no_argument, nullptr, 'h'},
        {"verbose", no_argument, nullptr, 'v'},
        {"median", no_argument, nullptr, 'm'},
        {"trader_info", no_argument, nullptr, 'i'},
        {"time_travelers", no_argument, nullptr, 't'},
        {nullptr, 0, nullptr, 0}
    };

    int c;
    while ((c = getopt_long(argc, argv, "hvmit", longOpts, nullptr)) != -1) {
        switch(c) {
            case 'h': printHelp(argv[0]); return 0;
            case 'v': options.verbose = true; break;
            case 'm': options.median = true; break;
            case 'i': options.traderInfo = true; break;
            case 't': options.timeTravelers = true; break;
            default:   return 1;
        }
    }

    string junk;
    string mode;
    uint32_t numTraders;
    uint32_t numStocks;

    getline(cin, junk);
    cin >> junk >> mode;
    cin >> junk >> numTraders;
    cin >> junk >> numStocks;

    P2random::GenStream gen;
    if (mode == "PR") {
        uint32_t seed;
        uint32_t numOrders;
        uint32_t arrivalRate;
        
        cin >> junk >> seed;
        cin >> junk >> numOrders;
        cin >> junk >> arrivalRate;
        gen.init(seed, numTraders, numStocks, numOrders, arrivalRate);
    }

    cout << "Processing orders...\n";
    Market market(options, numTraders, numStocks);
    if (mode == "PR") {
        market.processOrders(gen);
    } else {
        market.processOrders(cin);
 
    }

    return 0;
}