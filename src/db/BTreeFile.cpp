#include <cstring>
#include <db/BTreeFile.hpp>
#include <db/Database.hpp>
#include <db/IndexPage.hpp>
#include <db/LeafPage.hpp>
#include <functional>
#include <stdexcept>

using namespace db;

BTreeFile::BTreeFile(const std::string &name, const TupleDesc &td, size_t key_index)
    : DbFile(name, td), key_index(key_index) {
}

void BTreeFile::insertTuple(const Tuple &t) {
    // Structure for propagating split information up the tree
    struct SplitResult {
        int promoted_key;
        size_t right_child;
        bool split_happened;
    };

    // Helper: recursively insert into subtree rooted at node_id
    std::function<SplitResult(size_t)> insert_recursive = [&](size_t node_id) -> SplitResult {
        BufferPool &pool = getDatabase().getBufferPool();
        Page &current_page = pool.getPage({name, node_id});
        IndexPage idx(current_page);

        int tuple_key = std::get<int>(t.get_field(key_index));

        // Determine which child pointer to follow
        size_t child_position = 0;
        while (child_position < idx.header->size && tuple_key >= idx.keys[child_position]) {
            child_position++;
        }

        // Check if children are leaf nodes
        if (!idx.header->index_children) {
            // Handle leaf insertion
            size_t target_leaf = idx.children[child_position];
            Page &leaf_page = pool.getPage({name, target_leaf});
            LeafPage target(leaf_page, td, key_index);

            bool is_full = target.insertTuple(t);
            pool.markDirty({name, target_leaf});

            if (!is_full) {
                return {0, 0, false}; // Success, no split
            }

            // Need to split the leaf
            size_t sibling_id = numPages++;
            Page &sibling_page = pool.getPage({name, sibling_id});
            LeafPage sibling(sibling_page, td, key_index);

            sibling.header->size = 0;

            int median = target.split(sibling); // split handles sibling.next_leaf
            target.header->next_leaf = sibling_id; // Update target to point to sibling

            pool.markDirty({name, target_leaf});
            pool.markDirty({name, sibling_id});

            // Attempt to insert median into current index node
            bool idx_full = idx.insert(median, sibling_id);
            pool.markDirty({name, node_id});

            if (!idx_full) {
                return {0, 0, false}; // Inserted successfully
            }

            // Index node is also full - must split
            size_t new_index_id = numPages++;
            Page &new_index_page = pool.getPage({name, new_index_id});
            IndexPage new_idx(new_index_page);

            new_idx.header->size = 0;
            new_idx.header->index_children = idx.header->index_children;

            int promoted = idx.split(new_idx);
            pool.markDirty({name, node_id});
            pool.markDirty({name, new_index_id});

            return {promoted, new_index_id, true}; // Propagate split
        }

        // Recursive case: traverse deeper into tree
        SplitResult result = insert_recursive(idx.children[child_position]);

        if (!result.split_happened) {
            return {0, 0, false}; // No split in subtree
        }

        // Child split occurred - insert promoted key
        bool needs_split = idx.insert(result.promoted_key, result.right_child);
        pool.markDirty({name, node_id});

        if (!needs_split) {
            return {0, 0, false}; // Successfully absorbed split
        }

        // Current node must split
        size_t new_node_id = numPages++;
        Page &new_node_page = pool.getPage({name, new_node_id});
        IndexPage new_node(new_node_page);

        new_node.header->size = 0;
        new_node.header->index_children = idx.header->index_children;

        int key_to_promote = idx.split(new_node);
        pool.markDirty({name, node_id});
        pool.markDirty({name, new_node_id});

        return {key_to_promote, new_node_id, true};
    };

    BufferPool &pool = getDatabase().getBufferPool();

    // Handle first insertion into empty tree
    if (numPages == 1) {
        // Set up root as index node
        IndexPage root_node(pool.getPage({name, root_id}));
        root_node.header->size = 0;
        root_node.header->index_children = false;

        // Create first leaf
        size_t first_leaf = numPages++;
        LeafPage initial_leaf(pool.getPage({name, first_leaf}), td, key_index);
        initial_leaf.header->size = 0;
        initial_leaf.header->next_leaf = 0;
        initial_leaf.insertTuple(t);

        root_node.children[0] = first_leaf;
        pool.markDirty({name, root_id});
        pool.markDirty({name, first_leaf});
        return;
    }

    // Perform insertion starting from root
    SplitResult root_split = insert_recursive(root_id);

    if (!root_split.split_happened) {
        return; // Insertion complete without root split
    }

    // Handle root split by creating new root
    IndexPage old_root(pool.getPage({name, root_id}));

    // Copy old root to new left child
    size_t left_child_id = numPages++;
    IndexPage left_child(pool.getPage({name, left_child_id}));

    left_child.header->size = old_root.header->size;
    left_child.header->index_children = old_root.header->index_children;

    for (size_t i = 0; i <= old_root.header->size; i++) {
        left_child.children[i] = old_root.children[i];
        if (i < old_root.header->size) {
            left_child.keys[i] = old_root.keys[i];
        }
    }
    pool.markDirty({name, left_child_id});

    // Rebuild root with promoted key
    old_root.header->size = 1;
    old_root.header->index_children = true;
    old_root.keys[0] = root_split.promoted_key;
    old_root.children[0] = left_child_id;
    old_root.children[1] = root_split.right_child;
    pool.markDirty({name, root_id});
}

void BTreeFile::deleteTuple(const Iterator &it) {
    // Do not implement
}

Tuple BTreeFile::getTuple(const Iterator &it) const {
    Page &page = getDatabase().getBufferPool().getPage({name, it.page});
    const LeafPage leaf(page, td, key_index);
    return leaf.getTuple(it.slot);
}

void BTreeFile::next(Iterator &it) const {
    Page &page = getDatabase().getBufferPool().getPage({name, it.page});
    const LeafPage leaf(page, td, key_index);
    it.slot++;

    if (it.slot < leaf.header->size) { return; }

    if (leaf.header->next_leaf != 0) {
        it.page = leaf.header->next_leaf;
        it.slot = 0;
    } else {
        it.page = end().page;
        it.slot = end().slot;
    }
}

Iterator BTreeFile::begin() const {
    if (numPages <= 1) return end();

    size_t current_node = root_id;
    BufferPool &buffer_pool = getDatabase().getBufferPool();

    // Descend tree until reaching leaf level
    bool at_leaf_level = false;
    while (!at_leaf_level) {
        Page &node_page = buffer_pool.getPage({name, current_node});
        IndexPage internal_node(node_page);
        // Determine if next level contains leaves
        at_leaf_level = !internal_node.header->index_children;
        current_node = internal_node.children[0];
    }

    Page &leftmost_page = buffer_pool.getPage({name, current_node});
    LeafPage leftmost_leaf(leftmost_page, td, key_index);

    if (leftmost_leaf.header->size == 0) return end();
    return Iterator(*this, current_node, 0);
}

Iterator BTreeFile::end() const {
    return Iterator(*this, numPages, 0);
}
