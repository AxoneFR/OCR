#include "../include/neural_network/neural_network.h"
#include "../include/neural_network/emnlist_loader.h"

char get_expected_char(Dataset *dataset, int sample_index) {
    if (!dataset || sample_index < 0 || sample_index >= dataset->count) {
        return '?';
    }

    for (int k = 0; k < NB_OUTPUTS; k++) {
        if (dataset->targets[sample_index][k] > 0.5) {
            return (char)('A' + k);
        }
    }

    return '?';
}

int main(){

    srand(time(NULL));

    Network *net = malloc(sizeof(Network));
    init_network(net);

    // double xnor_raw[4][2] = { {0.0, 0.0}, {0.0, 1.0}, {1.0, 0.0}, {1.0, 1.0} };
    // double targets_raw[4][1] = { {1.0}, {0.0}, {0.0}, {1.0} };
    // double *xnor_inputs[4] = { xnor_raw[0], xnor_raw[1], xnor_raw[2], xnor_raw[3] };
    // double *xnor_targets[4] = { targets_raw[0], targets_raw[1], targets_raw[2], targets_raw[3] };

    // double lr = 0.5;
    // int epochs = 50000;

    // complete_train(net, epochs, lr, 4, xnor_inputs, xnor_targets);
    // show_wb(net);
    // save_network(net, "include/saved_networks/net1");

    // printf("Loaded model :\n");
    // Network *savedNet = load_network("include/saved_networks/net1");
    // if (savedNet){
    //     test_results(savedNet, 4, xnor_inputs, xnor_targets);

    //     for (size_t i = 0; i < 2; i++)
    //     {
    //         for (size_t j = 0; j < 2; j++)
    //         {
    //             double sample[2] = {i, j};
    //             predict_xnor(savedNet, sample);
    //         }
    //     }
        
    // }

    // for letters
    // training does not work as expected for now, fix train_complete

    // Dataset *dataset = load_emnist_dataset(
    //     "tests/emnist-letters-train-images-idx3-ubyte",
    //     "tests/emnist-letters-train-labels-idx1-ubyte",
    //     100000
    // );

    Dataset *dataset_fonts = load_emnist_dataset(
        "tests/printed-letters-images-idx3-ubyte",
        "tests/printed-letters-labels-idx1-ubyte",
        26000
    );

    //complete_train(net, 50, 0.07, dataset->count, dataset->inputs, dataset->targets);
    
    // complete_train(net, 50, 0.07, dataset_fonts->count, dataset_fonts->inputs, dataset_fonts->targets);
    // save_network(net, "include/saved_networks/net_letters");
    Network *saved = load_network("include/saved_networks/net_letters");

    for(int i = 0; i < 42; i++){
        char e = get_expected_char(dataset_fonts, i);
        char p = predict_char(saved, dataset_fonts->inputs[i]);
        printf("Expected letter : %c | Predicted letter : %c\n", e, p);
    }
    
    free_dataset(dataset_fonts);
    free(net);

    return EXIT_SUCCESS;
}