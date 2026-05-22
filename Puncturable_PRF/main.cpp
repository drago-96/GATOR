#include <iostream>
#include "pprf.h"

static void print_output(const pprf::Output& out) {
    for (auto b : out) {
        std::cout << static_cast<unsigned>(b) << " ";
    }
    std::cout << "\n";
}

int main() {
    try {
        const uint64_t n = 10;
        const uint64_t punctured = 5;

        // 1. Generate seed
        auto seed = pprf::generate_seed();

        //auto p = pprf::eval_full(seed, n, punctured);
        //std::cout << "PRF value at the puncturing position: " << std::endl;
        //print_output(p);

        std::cout << "\n**Evaluating the PRF at all positions, before puncturing** \n\n"; 
        for (int i = 0; i < n; i++){
            std::cout << "PRF(" << i << ") = ";
            print_output(pprf::eval_full(seed, n, i));
            std::cout << std::endl;
        }

        // 2. Build punctured key
        auto punctured_key = pprf::puncture(seed, n, punctured);

        std::cout << "**Punctured at index " << punctured << " **\n\n";

        std::cout <<  "**Evaluating PRF at all positions after puncturing, using the punctured key** \n \n";
        // 3. Evaluate some points
        for (uint64_t pos : {0, 4, 5, 6, 9, 1, 2, 3, 7}) {

            auto result = pprf::eval(punctured_key, pos);

            if (!result.has_value()) {
                std::cout << "PRF(" << pos << ") = ⊥ (punctured)\n";
                std::cout << std::endl;
            } else {
                std::cout << "PRF(" << pos << ") = ";
                print_output(*result);
                std::cout << std::endl;
            }
        }

        // 4. Trigger out-of-range error
        std::cout << "\nTrying out-of-range index:\n\n";
        pprf::eval(punctured_key, 20);

    } 
    catch (const pprf::OutOfRange& e) {
        std::cerr << "OutOfRange: " << e.what() << "\n\n";
    }
    catch (const pprf::InvalidKeyBlob& e) {
        std::cerr << "InvalidKeyBlob: " << e.what() << "\n\n";
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n\n";
    }
}
