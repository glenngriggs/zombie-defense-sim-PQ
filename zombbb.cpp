// Project identifier: 9504853406CBAC39EE89AA3AD238AA12CA198043
#include <algorithm>
#include <getopt.h>
#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <utility>
#include <cstdint>
#include "P2random.h"

using namespace std;


struct Options {
    bool verbose = false;
    bool stats = false;
    uint32_t statsnum;
    bool median = false;
};

struct Zombie {
    string name;
    uint32_t distance;
    uint32_t speed;
    uint32_t health;
    uint32_t rounds_active = 1;

    // Compute Estimated Time of Arrival (ETA)
    uint32_t eta() const {
        return distance / speed;
    }

    struct Compare {
        bool operator()(const Zombie* a, const Zombie* b) const {
            if (a->eta() != b->eta()) return a->eta() > b->eta();  // Lower ETA first
            if (a->health != b->health) return a->health > b->health;  // Lower health first
            return a->name > b->name;  // Lexicographically smaller name first
        }
    };
};

struct Game {
    uint32_t quiver_capacity;
    uint32_t random_seed;
    uint32_t max_rand_distance, max_rand_speed, max_rand_health;
    priority_queue<Zombie*, vector<Zombie*>, Zombie::Compare> pq;
    vector<Zombie*> all_zombies;
    bool verbose = false;
    bool stats = false;
    uint32_t statsnum = 0;
    vector<Zombie*> killOrder; 
    bool median = false;
    std::vector<uint32_t> destroyedTimes;
    uint32_t current_round = 1;
    uint32_t next_input_round = 1;
    bool player_alive = true;
    queue<pair<uint32_t, vector<Zombie*>>> pending_rounds;  // Stores input for future rounds
    priority_queue<uint32_t> lower_half;  // Max-heap (left side)
    priority_queue<uint32_t, vector<uint32_t>, greater<uint32_t>> upper_half;  // Min-heap (right side)

    
    void readInput() {
        // Discard the first comment line (starts with '#')
        {
            std::string commentLine;
            std::getline(std::cin, commentLine);
        }
    
        // Read the header parameters
        std::string temp;
        std::cin >> temp >> quiver_capacity;
        std::cin >> temp >> random_seed;
        std::cin >> temp >> max_rand_distance;
        std::cin >> temp >> max_rand_speed;
        std::cin >> temp >> max_rand_health;
    
        // Initialize the random generator once
        P2random::initialize(random_seed,
                             max_rand_distance,
                             max_rand_speed,
                             max_rand_health);
    
        // Read rounds in a single pass
        while (true) {
            // If we run out of tokens, stop
            if (!(std::cin >> temp))
                break;
    
            // Skip until we see '---'
            if (temp != "---")
                continue;
    
            // Now read the round info
            uint32_t round_number, num_random, num_named;
            std::cin >> temp >> round_number;
            std::cin >> temp >> num_random;
            std::cin >> temp >> num_named;
    
            // Create a temporary vector for this round's zombies
            std::vector<Zombie*> new_zombies;
            new_zombies.reserve(num_random + num_named);  // Slight optimization, not required
    
            // Generate random zombies
            for (uint32_t i = 0; i < num_random; i++) {
                std::string name  = P2random::getNextZombieName();
                uint32_t distance = P2random::getNextZombieDistance();
                uint32_t speed    = P2random::getNextZombieSpeed();
                uint32_t health   = P2random::getNextZombieHealth();

                Zombie* z = new Zombie{name, distance, speed, health};  //ujsed to be what is in named
                new_zombies.push_back(z);
            }
    
            // Read named zombies
            for (uint32_t i = 0; i < num_named; i++) {
                std::string name;
                uint32_t distance, speed, health;
                std::cin >> name >> temp >> distance >> temp >> speed >> temp >> health;
                //new_zombies.push_back({name, distance, speed, health});

                Zombie* z = new Zombie{name, distance, speed, health};
                new_zombies.push_back(z);
            }
    
            // Store for later spawning
            pending_rounds.push({round_number, new_zombies});
            if (pending_rounds.size() == 1) {
                // Track the soonest round number we have queued
                next_input_round = round_number;
            }
        }
    }

    void addDestroyedTime(uint32_t time) {
        if (lower_half.empty() || time <= lower_half.top()) {
            lower_half.push(time);
        } else {
            upper_half.push(time);
        }

    // Balance the heaps
        if (lower_half.size() > upper_half.size() + 1) {
            upper_half.push(lower_half.top());
            lower_half.pop();
        } else if (upper_half.size() > lower_half.size()) {
            lower_half.push(upper_half.top());
            upper_half.pop();
        }
    }

    uint32_t getMedian() {
        if (lower_half.size() > upper_half.size()) {
            return lower_half.top();
        }
        return (lower_half.top() + upper_half.top()) / 2;
    }
    
    
    void simulate() {
        while (player_alive && (!pq.empty() || !pending_rounds.empty())) {
            processRound();
        }
        
        if (player_alive) {
            if (!killOrder.empty()) {
                cout << "VICTORY IN ROUND " << (current_round - 1)
                     << "! " << killOrder.back()->name
                     << " was the last zombie.\n";
              } else {
                // Means we never destroyed any zombies
                cout << "VICTORY IN ROUND " << (current_round - 1) ///This was changed from !all zombies
                     << "! No zombies were created.\n";
              }
              
        }

        if (stats) {
            printStatistics();
        }
    }

    void processRound() {
        // Move to the next round
        if (verbose) {
            cout << "Round: " << current_round << endl;
        }

        // Move zombies closer  moved this down
        moveZombies();  

        // Check if the player is alive moved down
        if (!player_alive) {
            return;
        }

        // Spawn new zombies if this round is in the input
        if (!pending_rounds.empty() && pending_rounds.front().first == current_round) {
            //auto &zombiesThisRound = pending_rounds.front().second;
            auto frontPair = pending_rounds.front(); 
            pending_rounds.pop();
            if (!pending_rounds.empty()) {
                next_input_round = pending_rounds.front().first;
            } else {
                next_input_round = current_round + 1;
            }

            for (auto *z : frontPair.second) {
                all_zombies.push_back(z);
                pq.push(z);
                if (verbose) {
                    cout << "Created: " << z->name << " (distance: " << z->distance
                         << ", speed: " << z->speed << ", health: " << z->health << ")" << endl;
                }
            }
        }
    
        shootZombies();
    
        if (median) {
            cout << "At the end of round " << current_round
            << ", the median zombie lifetime is " << getMedian() << "\n";
        }

        // Move to the next round
        current_round++;    

    }

    void moveZombies() {
        bool killerFound = false;
        Zombie* killer = nullptr;
        // Move in the order they were created

        for (auto *z : all_zombies) {
            if (z->health == 0) continue; // already destroyed
            // Move
            uint32_t move_dist = min(z->distance, z->speed);
            z->distance -= move_dist;
            z->rounds_active++; 
            // Verbose
            if (verbose) {
                cout << "Moved: " << z->name
                     << " (distance: " << z->distance
                     << ", speed: " << z->speed
                     << ", health: " << z->health << ")\n";
            }
            // Check if player is eaten

            if (!killerFound && z->distance == 0) {
                killerFound = true;
                killer = z;
            }
        }

        if (killerFound) {
            cout << "DEFEAT IN ROUND " << current_round
                 << "! " << killer->name << " ate your brains!\n";
            player_alive = false;
        }
    }


    void shootZombies() {
        if (pq.empty()) return;  // ✅ If no zombies are left, do nothing
    
        uint32_t arrows_left = quiver_capacity;
        vector<Zombie*> survivors;
    
        while (!pq.empty() && arrows_left > 0) {
            Zombie* target = pq.top();
            pq.pop();
    
            if (target->health == 0) {
                killOrder.push_back(target);
                addDestroyedTime(target->rounds_active);
                continue;
            }
    
            // while (arrows_left > 0 && target->health > 0) {  //Fire until target is dead or arrows are gone
            //     target->health--;
            //     arrows_left--;
            // }

            uint32_t arrows_used = min(arrows_left, target->health);
            target->health -= arrows_used;
            arrows_left -= arrows_used;
    
            if (target->health == 0) {
                killOrder.push_back(target);
                addDestroyedTime(target->rounds_active);
                if(verbose){
                   cout << "Destroyed: " << target->name << " (distance: " << target->distance
                     << ", speed: " << target->speed << ", health: 0)" << endl; 
                }
            } else {
                survivors.push_back(target);
            }
        }
    
        // Reinsert surviving zombies into the priority queue
        for (Zombie* z : survivors) {
            pq.push(z);
        }
    }
    

    void printStatistics() {
        cout << "Zombies still active: "
             << count_if(all_zombies.begin(), all_zombies.end(),
                         [](Zombie* z) { return z->health > 0; })
             << "\n";
    
        // First / last zombies killed remain the same:
        cout << "First zombies killed:\n";
        size_t limit = min<size_t>(statsnum, killOrder.size());
        for (size_t i = 0; i < limit; i++) {
            cout << killOrder[i]->name << " " << (i + 1) << "\n";
        }
    
        cout << "Last zombies killed:\n";
        for (size_t i = killOrder.size(), label = limit; i > 0 && label > 0; ) {
            --i;
            cout << killOrder[i]->name << " " << label-- << "\n";
        }
    
        //
        // MOST ACTIVE
        // We want the top of the PQ to be the largest rounds_active,
        // tie-broken by lex order of name (smallest name should come out "on top" if the
        // rounds_active match). Since std::priority_queue is a max-heap by default,
        // we write a comparator that returns true if "b has higher priority than a".
        //
        // Here, "b has higher priority than a" if b->rounds_active > a->rounds_active, or
        // if rounds are equal and b->name < a->name. That translates into:
        //    return a->rounds_active < b->rounds_active
        //    OR if tie: a->name > b->name
        //
        auto cmpMost = [](Zombie* a, Zombie* b) {
            if (a->rounds_active != b->rounds_active)
                return a->rounds_active < b->rounds_active; 
            return a->name > b->name;
        };
    
        // Construct the PQ with (comparator, container).
        // The container is a copy of all_zombies (you can also move-construct).
        priority_queue<Zombie*, vector<Zombie*>, decltype(cmpMost)>
            mostActivePQ(cmpMost, vector<Zombie*>(all_zombies.begin(), all_zombies.end()));
    
        cout << "Most active zombies:\n";
        for (size_t i = 0; i < statsnum && !mostActivePQ.empty(); i++) {
            Zombie* z = mostActivePQ.top();
            mostActivePQ.pop();
            cout << z->name << " " << z->rounds_active << "\n";
        }
    
        //
        // LEAST ACTIVE
        // For the "least active," we want the top to be the smallest rounds_active,
        // tie-broken by lex order of name. One way: if a->rounds_active > b->rounds_active
        // => a has lower priority => we want b on top. 
        // So we return "true" if a is "less priority" than b.
        //
        auto cmpLeast = [](Zombie* a, Zombie* b) {
            if (a->rounds_active != b->rounds_active)
                return a->rounds_active > b->rounds_active;
            return a->name > b->name;
        };
    
        priority_queue<Zombie*, vector<Zombie*>, decltype(cmpLeast)>
            leastActivePQ(cmpLeast, vector<Zombie*>(all_zombies.begin(), all_zombies.end()));
    
        cout << "Least active zombies:\n";
        for (size_t i = 0; i < statsnum && !leastActivePQ.empty(); i++) {
            Zombie* z = leastActivePQ.top();
            leastActivePQ.pop();
            cout << z->name << " " << z->rounds_active << "\n";
        }
    }
    
    
};


void printHelp(const char *command);
void parseOptions(int argc, char **argv, Options &options);

int main(int argc, char **argv) {
    ios_base::sync_with_stdio(false);

    Options options;
    parseOptions(argc, argv, options);

    Game game;
    game.verbose = options.verbose;
    game.median = options.median;
    game.stats = options.stats;
    game.statsnum = options.statsnum;

    // Read input (Next step: Implement `game.readInput()`)
    game.readInput();

    // Run the simulation
    game.simulate();



    //FOR DELETING
    while (!game.pending_rounds.empty()) {
        // Copy out the front pair
        auto frontPair = game.pending_rounds.front();
        game.pending_rounds.pop();
    
        // Delete each Zombie* in that pair’s vector
        for (auto *z : frontPair.second) {
            delete z; 
        }
    }

    for (auto *z : game.all_zombies) {
        delete z;
    }
    game.all_zombies.clear();

    return 0;
}

void printHelp(const char *command) {
    cout << "Usage: " << command << " [options] < inputfile\n";
    cout << "Options:\n";
    cout << "  -h, --help              Show this help message and exit\n";
    cout << "  -c, --captain <STACK|QUEUE>  Set the Captain's routing container\n";
    cout << "  -f, --first-mate <STACK|QUEUE>  Set the First Mate's routing container\n";
    cout << "  -o, --hunt-order <ORDER>  Set the hunt order (e.g., NESW)\n";
    cout << "  -p, --show-path <M|L>   Show the path as a Map (M) or List (L)\n";
    cout << "  -v, --verbose           Enable verbose output\n";
    cout << "  -s, --statistics           Display search statistics\n";
}

void parseOptions(int argc, char **argv, Options &options) {
    int choice;
    int index = 0;
    static struct option long_options[] = {
        {"help", no_argument, nullptr, 'h'},
        {"median", no_argument, nullptr, 'm'},
        {"verbose", no_argument, nullptr, 'v'},
        {"statistics", required_argument, nullptr, 's'},
        {nullptr, 0, nullptr, '\0'}
    };

    while ((choice = getopt_long(argc, argv, "hmvs:", long_options, &index)) != -1) {
        switch (choice) {
        case 'h':
            printHelp(argv[0]);
            exit(0);
        case 'm':
            options.median = true;
            break;
        case 'v':
            options.verbose = true;
            break;
        case 's':
            //need to process the number that comes after stats
            options.stats = true;
            options.statsnum = atoi(optarg);
            break;
        default:
            cerr << "Unknown option\n";
            exit(1); 
        }
    }
}
