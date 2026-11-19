#ifndef BTREE_H //B Tree
#define BTREE_H

#include <iostream>
#include <vector>

template <typename T>
class BTreeNode {
public:
    std::vector<T> keys;
    std::vector<BTreeNode<T>*> children;
    bool isLeaf;
    int t; // Minimum degree t

    BTreeNode(int _t, bool _isLeaf) : isLeaf(_isLeaf), t(_t) {
        keys.reserve(2 * t - 1);
        children.reserve(2 * t);
    }

    ~BTreeNode() {
        for (BTreeNode<T>* child : children) {
            delete child;
        }
    }

    T* search(const T& k) { //looks for key at this node, returns pointer if found and nullptr if unfound.
        int i = 0;
        while (i < static_cast<int>(keys.size()) && keys[i] < k) { //looks until next key is bigger than desired key
            i++;
        }

        if (i < static_cast<int>(keys.size()) && !(keys[i] < k) && !(k < keys[i])) { //checks if key at i is equal to k
            return &keys[i];
        }

        if (isLeaf) { // end loop if were at a leaf
            return nullptr;
        }

        return children[i]->search(k); //if not at a leaf, keep searching
    }

    void insertNonFull(const T& k) { //Clean insertion
        int i = static_cast<int>(keys.size()) - 1; //get size for correct index

        if (isLeaf) { //at leaf, insert
            keys.push_back(k); // Expand vector and place k at the front
            while (i >= 0 && k < keys[i]) { // search for proper spot
                keys[i + 1] = keys[i];
                i--;
            }
            keys[i + 1] = k; // proper spot found
        } else { //not at leaf yet
            while (i >= 0 && k < keys[i]) {
                i--;
            }
            i++;

            // if child is full, split it
            if (static_cast<int>(children[i]->keys.size()) == 2 * t - 1) {
                splitChild(i, children[i]);

                //check which new child gets k
                if (keys[i] < k) {
                    i++;
                }
            }
            children[i]->insertNonFull(k); // reinsert at new child.
        }
    }

    void splitChild(int i, BTreeNode<T>* y) { //splits full child y at index i
        BTreeNode<T>* z = new BTreeNode<T>(y->t, y->isLeaf);

        for (int j = 0; j < t - 1; j++) { //move the last t - 1 keys to y to z
            z->keys.push_back(y->keys[j + t]);
        }

        if (!y->isLeaf) { //move the last t children of y to z if y is not a leaf
            for (int j = 0; j < t; j++) {
                z->children.push_back(y->children[j + t]);
            }
            y->children.resize(t);
        }

        T medianKey = y->keys[t - 1]; // pickout median
        y->keys.resize(t - 1);

        children.insert(children.begin() + i + 1, z); //insert z as child of this node

        keys.insert(keys.begin() + i, medianKey); // move median up into this node
    }

    void traverse() const { // test / verification function
        int i;
        for (i = 0; i < static_cast<int>(keys.size()); i++) {
            if (!isLeaf) {
                children[i]->traverse();
            }
            std::cout << keys[i] << "\n";
        }
        if (!isLeaf) {
            children[i]->traverse();
        }
    }
};

template <typename T>
class BTree { //B tree type
private:
    BTreeNode<T>* root; //initial root node
    int t; // Minimum degree t

public:
    explicit BTree(int _t) : root(nullptr), t(_t) {}

    ~BTree() {
        delete root;
    }

    BTree(const BTree&) = delete; //shallow copies cause errors, so not allowed
    BTree& operator=(const BTree&) = delete;

    T* search(const T& k) { //BTree search -> Node search
        return (root == nullptr) ? nullptr : root->search(k);
    }

    void insert(const T& k) { //insert new node
        if (root == nullptr) {
            root = new BTreeNode<T>(t, true);
            root->keys.push_back(k);
            return;
        }

        if (static_cast<int>(root->keys.size()) == 2 * t - 1) { //if root is full, tree grows in height and root splits
            BTreeNode<T>* newRoot = new BTreeNode<T>(t, false);
            newRoot->children.push_back(root);
            newRoot->splitChild(0, root);

            int i = 0;
            if (newRoot->keys[0] < k) {
                i++;
            }
            newRoot->children[i]->insertNonFull(k);
            root = newRoot;
        } else { //if not full, insert as normal
            root->insertNonFull(k);
        }
    }

    void printInOrder() const { //inorder print for test / verification
        if (root != nullptr) {
            root->traverse();
        }
    }
};

#endif