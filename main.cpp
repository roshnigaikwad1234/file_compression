#include <iostream>
#include <fstream>
#include <unordered_map>
#include <queue>
#include <vector>
#include <thread>
#include <mutex>
#include <string>

using namespace std;

// Node of Huffman Tree
class Node {
public:
    char ch;
    int freq;
    Node* left;
    Node* right;

    Node(char c, int f) {
        ch = c;
        freq = f;
        left = nullptr;
        right = nullptr;
    }
};

// Comparator for Min Heap
class Compare {
public:
    bool operator()(Node* a, Node* b) {
        return a->freq > b->freq;
    }
};

unordered_map<char, string> huffmanCodes;
mutex mtx;

// Generate Huffman codes using DFS
void generateCodes(Node* root, string code) {
    if (root == nullptr)
        return;

    // Leaf node means actual character
    if (root->left == nullptr && root->right == nullptr) {
        huffmanCodes[root->ch] = code;
        return;
    }

    generateCodes(root->left, code + "0");
    generateCodes(root->right, code + "1");
}

// Build Huffman Tree
Node* buildTree(const string& text) {
    unordered_map<char, int> freq;

    // Frequency count
    for (char ch : text) {
        freq[ch]++;
    }

    priority_queue<Node*, vector<Node*>, Compare> minHeap;

    // Push every character as node into heap
    for (auto pair : freq) {
        minHeap.push(new Node(pair.first, pair.second));
    }

    // Combine lowest frequency nodes
    while (minHeap.size() > 1) {
        Node* left = minHeap.top();
        minHeap.pop();

        Node* right = minHeap.top();
        minHeap.pop();

        Node* parent = new Node('\0', left->freq + right->freq);
        parent->left = left;
        parent->right = right;

        minHeap.push(parent);
    }

    return minHeap.top();
}

// Thread function: compress one chunk
void compressChunk(const string& chunk, string& compressedBits) {
    string localBits;

    for (char ch : chunk) {
        localBits += huffmanCodes[ch];
    }

    lock_guard<mutex> lock(mtx);
    compressedBits += localBits;
}

int main() {
    // Step 1: Read input file
    ifstream inputFile("input.txt");

    if (!inputFile) {
        cout << "Could not open input.txt\n";
        return 1;
    }

    string text((istreambuf_iterator<char>(inputFile)),
                 istreambuf_iterator<char>());

    inputFile.close();

    if (text.empty()) {
        cout << "input.txt is empty\n";
        return 1;
    }

    // Step 2: Build Huffman Tree
    Node* root = buildTree(text);

    // Step 3: Generate Huffman Codes
    generateCodes(root, "");

    cout << "Generated Huffman Codes:\n";

    for (auto pair : huffmanCodes) {
        if (pair.first == ' ')
            cout << "[space]"
                 << " : " << pair.second << endl;
        else if (pair.first == '\n')
            cout << "[newline]"
                 << " : " << pair.second << endl;
        else
            cout << pair.first << " : " << pair.second << endl;
    }

    // Step 4: Divide text into chunks for multithreading
    int numThreads = 4;

    vector<string> chunks(numThreads);

    int chunkSize = text.size() / numThreads;

    for (int i = 0; i < numThreads; i++) {
        int start = i * chunkSize;

        if (i == numThreads - 1)
            chunks[i] = text.substr(start);
        else
            chunks[i] = text.substr(start, chunkSize);
    }

    // Step 5: Compress each chunk in parallel
    string compressedBits;
    vector<thread> threads;

    for (int i = 0; i < numThreads; i++) {
        threads.push_back(thread(compressChunk,
                                 ref(chunks[i]),
                                 ref(compressedBits)));
    }

    for (auto& t : threads) {
        t.join();
    }

    // Step 6: Store compressed bits into actual bytes
    ofstream outputFile("compressed.bin", ios::binary);

    if (!outputFile) {
        cout << "Could not create compressed.bin\n";
        return 1;
    }

    unsigned char byte = 0;
    int bitCount = 0;

    for (char bit : compressedBits) {
        byte = byte << 1;

        if (bit == '1')
            byte = byte | 1;

        bitCount++;

        // Write one full byte after every 8 bits
        if (bitCount == 8) {
            outputFile.put(byte);
            byte = 0;
            bitCount = 0;
        }
    }

    // If remaining bits are less than 8
    if (bitCount > 0) {
        byte = byte << (8 - bitCount);
        outputFile.put(byte);
    }

    outputFile.close();

    // Step 7: Calculate file sizes
    ifstream inSize("input.txt", ios::binary | ios::ate);
    long long inputSize = inSize.tellg();
    inSize.close();

    ifstream outSize("compressed.bin", ios::binary | ios::ate);
    long long outputSize = outSize.tellg();
    outSize.close();

    // Step 8: Show result
    cout << "\nCompression completed successfully!\n";
    cout << "Compressed file saved as compressed.bin\n";

    cout << "\nInput File Size  : " << inputSize << " bytes";
    cout << "\nOutput File Size : " << outputSize << " bytes";

    double reduction = ((double)(inputSize - outputSize) / inputSize) * 100;

    cout << "\nCompression Reduced By : " << reduction << "%\n";

    return 0;
}