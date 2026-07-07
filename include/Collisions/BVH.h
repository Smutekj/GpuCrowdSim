#pragma once

#include <set>
#include <unordered_map>
#include <queue>
#include <limits>

#include "AABB.h"
#include "ContiguousColony.h"
#include "IndexSet.h"

struct RayCastData
{
    int entity_ind;
    utils::Vector2f hit_point;
    utils::Vector2f hit_normal;
};

struct ObjectPairListEntry
{
    std::size_t object_ind1;
    std::size_t object_ind2;
};

class BoundingVolumeTree
{
    using NodeId = std::size_t;
    static constexpr NodeId NULL_NODE = std::numeric_limits<std::size_t>::max();

public:
    struct BVHNode
    {
        AABB rect;
        NodeId child_index_1 = NULL_NODE;
        NodeId child_index_2 = NULL_NODE;
        NodeId parent_index = NULL_NODE; //! parent index is used also as a next pointer in free list!
        int object_index = -1;
        int height = 0;

        bool isLeaf() const
        {
            return child_index_1 == NULL_NODE && child_index_2 == NULL_NODE;
        }
    };

public:
    BoundingVolumeTree();

    const BVHNode &getNode(int node_index) const;

    void addObject(AABB rect, int object_index);
    void removeObject(int object_index);
    void clear();
    
    void applyOffset(utils::Vector2f offset);

    const std::size_t  getObjectsCount() const;
    const AABB &getObjectRect(int object_ind) const;

    const std::vector<std::pair<int, int>> &findClosePairsWithin();
    const std::vector<std::pair<int, int>> &findClosePairsWithin(AABB bounds);
    std::vector<std::pair<int, int>> findClosePairsWith(BoundingVolumeTree &tree) const;
    std::vector<std::pair<int, int>> findClosePairsWith2(BoundingVolumeTree &tree);
    std::vector<std::pair<int, int>> findClosePairsWith2(BoundingVolumeTree &tree, AABB bounds);

    std::vector<int> findIntersectingLeavesObject(int object_id) const;

    std::vector<int> findIntersectingLeaves(AABB rect) const;
    std::vector<int> rayCast(utils::Vector2f from, utils::Vector2f dir, float length);

    bool intersectsLine(utils::Vector2f from, utils::Vector2f to, AABB rect);

    bool isEmpty() const;

private:
    NodeId getFreeNode();
    void addNodeToFreeList(BoundingVolumeTree::NodeId node_id);

    int maxBalanceFactor() const;
    bool isLeaf(int node_index) const;
    int balance(int index);
    void removeLeaf(int leaf_index);
    int findBestSibling(const AABB &new_rect);
    int findBestSiblingGreedy(const AABB &new_rect);
    std::vector<int> findIntersectingLeaves(NodeId node_id) const;
    std::vector<NodeId> findIntersectingLeaveNodes(AABB rect) const;
    bool containsCycle() const;
    bool isConsistent() const;
    int calcMaxDepth() const;
    void moveNodeUp(int going_up_index);
    void refitFrom(int node_index);

private:
    std::vector<BVHNode> m_nodes;
    utils::ContiguousColony<NodeId, int> m_object2node_indices; //! mapping from objects to leaves

    std::size_t m_nodes_count = 0;
    NodeId m_free_list_head = NULL_NODE;

    NodeId m_root_ind = NULL_NODE;
    std::vector<std::pair<int, int>> m_close_pairs;
    
};
