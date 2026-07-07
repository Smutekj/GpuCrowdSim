#include "BVH.h"

#include <stack>
#include <queue>
#include <atomic>
#include <array>
#include <thread>
#include <iostream>
#include <execution>
#include <algorithm>
#include <unordered_set>

BoundingVolumeTree::BoundingVolumeTree()
    : m_nodes(1)
{
}

const BoundingVolumeTree::BVHNode &BoundingVolumeTree::getNode(int node_index) const
{
    return m_nodes.at(node_index);
}

//! \brief adds new leaf node holding object with index \p object_index
//! \brief which is bound by rectangle \p rect
//! \brief the object with that index must not exist in the tree!
//! \brief finds suitable place for the new node so as to minimize tree volume increase
//! \brief (unless tree is empty) creates 2 new nodes (one leaf for the object and one internal)
//! \brief in the new tree each internal node has exactly two children!
void BoundingVolumeTree::addObject(AABB rect, int object_index)
{
    assert(!m_object2node_indices.contains(object_index));

    NodeId new_parent = getFreeNode();
    if (isEmpty()) //! tree is empty so the object becomes root
    {
        m_root_ind = new_parent;
        m_object2node_indices.insert(object_index, m_root_ind);
        m_nodes[m_root_ind] = {.rect = rect, .object_index = object_index};
        return;
    }

#if defined(DEBUG)
    assert(!containsCycle());
    assert(isConsistent());
#endif

    NodeId new_leaf = getFreeNode();
    assert(!m_object2node_indices.contains(object_index));
    m_object2node_indices.insert(object_index, new_leaf);

    //! find best sibling
    int best_index = findBestSibling(rect);

    int old_parent = m_nodes.at(best_index).parent_index;
    m_nodes.at(new_parent).child_index_1 = best_index;
    m_nodes.at(new_parent).child_index_2 = new_leaf;
    m_nodes.at(new_parent).parent_index = old_parent;
    m_nodes.at(new_parent).height = m_nodes.at(best_index).height + 1;

    //! fix old parents children
    if (old_parent != NULL_NODE) //! not a root
    {
        if (m_nodes.at(old_parent).child_index_1 == best_index)
        {
            m_nodes.at(old_parent).child_index_1 = new_parent;
        }
        else
        {
            m_nodes.at(old_parent).child_index_2 = new_parent;
        }
    }
    else
    { //! best sibling was a root
        m_root_ind = new_parent;
    }

    m_nodes.at(best_index).parent_index = new_parent;
    m_nodes.at(new_leaf).parent_index = new_parent;
    m_nodes.at(new_leaf).rect = rect;
    m_nodes.at(new_leaf).object_index = object_index;
    m_nodes.at(new_parent).rect = makeUnion(m_nodes.at(best_index).rect, rect);

    //! refit bounding volumes
    refitFrom(m_nodes.at(new_leaf).parent_index);

    assert(!containsCycle());
    assert(isConsistent());
    //! profit
}

//! \brief removes object with \p object_index from the tree
//! \brief the object must be present in the tree!
void BoundingVolumeTree::removeObject(int object_index)
{
    assert(m_object2node_indices.contains(object_index));

    auto leaf_index = m_object2node_indices.get(object_index);

    removeLeaf(leaf_index);
    m_object2node_indices.erase(object_index);

    assert(!containsCycle());
    assert(isConsistent());
}

//! \brief removes leaf with node index \p leaf index
//! \brief does necessary bookeeping and refits the bounding volumes
void BoundingVolumeTree::removeLeaf(int leaf_index)
{
    assert(m_nodes.at(leaf_index).isLeaf());

    if (leaf_index == m_root_ind) //! there is just one leaf thus it is root
    {
        addNodeToFreeList(leaf_index);
        m_root_ind = NULL_NODE;
        return;
    }

    const auto &removed_leaf_node = m_nodes[leaf_index];
    const auto removed_internal_index = removed_leaf_node.parent_index;
    const auto &removed_internal_node = m_nodes[removed_internal_index];

    bool is_left = true;
    auto sibling_index = removed_internal_node.child_index_2;
    if (leaf_index == removed_internal_node.child_index_2)
    {
        is_left = false;
        sibling_index = removed_internal_node.child_index_1;
    }
    auto &sibling_node = m_nodes[sibling_index];

    if (removed_internal_node.parent_index != NULL_NODE)
    {
        sibling_node.parent_index = removed_internal_node.parent_index;

        auto &internal_parent = m_nodes[removed_internal_node.parent_index];

        if (internal_parent.child_index_1 == removed_internal_index)
        {
            internal_parent.child_index_1 = sibling_index;
        }
        else
        {
            internal_parent.child_index_2 = sibling_index;
        }
        const auto &child1 = m_nodes[internal_parent.child_index_1];
        const auto &child2 = m_nodes[internal_parent.child_index_2];
        internal_parent.rect = makeUnion(child1.rect, child2.rect);
        internal_parent.height = 1 + std::max(child1.height, child2.height);
    }
    else
    { //! parent of leaf is root  -> the sibling is the new root
        sibling_node.parent_index = NULL_NODE;
        m_root_ind = sibling_index;
    }

    //! deactivate removed node
    m_nodes[leaf_index].child_index_1 = NULL_NODE;
    m_nodes[leaf_index].child_index_2 = NULL_NODE;
    m_nodes[leaf_index].parent_index = NULL_NODE;
    m_nodes[leaf_index].height = 0;
    addNodeToFreeList(leaf_index);
    if (removed_internal_index != NULL_NODE)
    {
        m_nodes[removed_internal_index].child_index_1 = NULL_NODE;
        m_nodes[removed_internal_index].child_index_2 = NULL_NODE;
        m_nodes[removed_internal_index].parent_index = NULL_NODE; //! refit volumes for ancenstors
        m_nodes[removed_internal_index].height = 0;
        addNodeToFreeList(removed_internal_index);
    }

    refitFrom(sibling_node.parent_index);
}

//! \brief refits bounding volumes of all parent m_nodes m_nodes
//! \brief  from \p starting_node_index towards root
void BoundingVolumeTree::refitFrom(int starting_node_index)
{
    int current_index = starting_node_index;
    while (current_index != NULL_NODE)
    {
        current_index = balance(current_index);

        auto &current_node = m_nodes[current_index];
        const auto &child_1 = m_nodes[current_node.child_index_1];
        const auto &child_2 = m_nodes[current_node.child_index_2];
        current_node.rect = makeUnion(child_1.rect, child_2.rect);
        current_node.height = 1 + std::max(child_1.height, child_2.height);

        current_index = m_nodes[current_index].parent_index;
    }
}

//! \brief finds best sibling for the new_rect
//! \brief so as to minimize increase in tree volume upon addition
//! \brief should find the best option and thus makes higher quality trees but slower
int BoundingVolumeTree::findBestSibling(const AABB &new_rect)
{
    auto calcCostChange = [&new_rect, this](int node_index)
    {
        return makeUnion(m_nodes[node_index].rect, new_rect).getVolume() - m_nodes[node_index].rect.getVolume();
    };

    int best_index = m_root_ind;
    auto current_index = m_root_ind;
    float insertion_cost = makeUnion(m_nodes.at(m_root_ind).rect, new_rect).getVolume();

    struct TreeNode
    {
        NodeId node_ind;
        float cost;
    };
    static std::vector<TreeNode> to_visit;
    std::priority_queue pq(to_visit.begin(), to_visit.end(), [](const TreeNode &p1, const TreeNode &p2)
                           { return p1.cost < p2.cost; });
    pq.push({m_root_ind, 0});

    float best_cost = insertion_cost;

    while (!pq.empty())
    {
        auto [current_index, cumulated_cost] = pq.top();
        pq.pop();

        auto current_cost = makeUnion(m_nodes[current_index].rect, new_rect).getVolume();

        auto child1 = m_nodes[current_index].child_index_1;
        auto child2 = m_nodes[current_index].child_index_2;

        //! cost of changing current node
        auto cost_of_exchange = current_cost + cumulated_cost;

        cumulated_cost += current_cost - m_nodes[current_index].rect.getVolume();

        if (cost_of_exchange < best_cost)
        {
            best_cost = cost_of_exchange;
            best_index = current_index;
        }

        bool is_leaf = child1 == NULL_NODE && child2 == NULL_NODE;
        auto cost_lower_bound = new_rect.getVolume() + cumulated_cost;
        if (cost_lower_bound < best_cost && !is_leaf)
        {
            pq.push({child1, cumulated_cost});
            pq.push({child2, cumulated_cost});
        }
    }
    return best_index;
}

//! \brief tries to find best sibling for the new_rect
//! \brief so as to minimize increase in tree volume upon addition
//! \brief does not necessarily find the best option, but is faster and generally good enough
int BoundingVolumeTree::findBestSiblingGreedy(const AABB &new_rect)
{
    auto calcCostChange = [&new_rect, this](int node_index)
    {
        return makeUnion(m_nodes.at(node_index).rect, new_rect).getVolume() - m_nodes.at(node_index).rect.getVolume();
    };

    int current_index = m_root_ind;
    while (!m_nodes.at(current_index).isLeaf())
    {
        auto current_cost = makeUnion(m_nodes.at(current_index).rect, new_rect).getVolume();
        auto combined_vol = makeUnion(m_nodes.at(current_index).rect, new_rect).getVolume();
        float vol = m_nodes.at(current_index).rect.getVolume();
        float cumulated_cost = (combined_vol - vol);
        float cost = combined_vol;

        auto child1 = m_nodes.at(current_index).child_index_1;
        auto child2 = m_nodes.at(current_index).child_index_2;

        //! cost of changing current node
        auto cost_of_exchange = current_cost + cumulated_cost;

        float cost_1;
        auto new_vol = makeUnion(m_nodes.at(child1).rect, new_rect).getVolume();
        if (!m_nodes.at(child1).isLeaf())
        {
            cost_1 = new_vol + cumulated_cost;
        }
        else
        {
            auto old_vol = m_nodes.at(child1).rect.getVolume();
            cost_1 = new_vol - old_vol + cumulated_cost;
        }

        float cost_2;
        new_vol = makeUnion(m_nodes.at(child2).rect, new_rect).getVolume();
        if (!m_nodes.at(child2).isLeaf())
        {
            cost_2 = new_vol + cumulated_cost;
        }
        else
        {
            auto old_vol = m_nodes.at(child2).rect.getVolume();
            cost_2 = new_vol - old_vol + cumulated_cost;
        }
        if (cost < cost_1 && cost < cost_2)
        {
            break;
        }
        if (cost_1 < cost_2)
        {
            current_index = child1;
        }
        else
        {
            current_index = child2;
        }
    }
    return current_index;
}

bool BoundingVolumeTree::isLeaf(int node_index) const
{
    return m_nodes.at(node_index).child_index_1 == NULL_NODE && m_nodes.at(node_index).child_index_2 == NULL_NODE;
}

//! \brief checks if tree contains cycles thus not being a tree (good for debugging)
bool BoundingVolumeTree::containsCycle() const
{
    if (isEmpty())
    {
        return false; //! no cycles in empty trees
    }
    std::vector<bool> visited(m_nodes.size(), false);
    std::stack<int> to_visit;
    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {
        auto current = to_visit.top();
        to_visit.pop();
        if (visited[current])
        {
            return true;
        }
        visited[current] = true;
        if (m_nodes.at(current).child_index_1 != NULL_NODE)
        {
            to_visit.push(m_nodes.at(current).child_index_1);
            to_visit.push(m_nodes.at(current).child_index_2);
        }
    }
    return false;
}

//! \brief for every node checks if the child of the node has parent that is the node
bool BoundingVolumeTree::isConsistent() const
{
    if (isEmpty())
    {
        return true;
    }
    std::vector<bool> visited(m_nodes.size(), false);
    std::stack<int> to_visit;
    to_visit.push(m_root_ind);

    const std::vector<NodeId> &node_ids = m_object2node_indices.data;
    const std::vector<int> &node2ent_id = m_object2node_indices.data_ind2id;

    //! check that all object nodes are leaves
    for (std::size_t i = 0; i < node_ids.size(); ++i)
    {
        NodeId node_ind = node_ids[i];
        int ent_id = node2ent_id[i];

        if (!m_nodes.at(node_ind).isLeaf())
        {
            return false;
        }
        if (m_nodes.at(node_ind).object_index != ent_id)
        {
            return false;
        }
        if (m_nodes.at(node_ind).parent_index == NULL_NODE && m_root_ind != node_ind)
        {
            return false;
        }
    }

    return true;
}

//! \brief does tree rotation on subtree at node_index \p index_a
//! \brief in order to make it more balanced
//! \returns index of the node that moved at position of node at \p index_a
int BoundingVolumeTree::balance(int index_a)
{

    assert(index_a != NULL_NODE);

    auto &node_a = m_nodes[index_a];
    if (node_a.isLeaf() || node_a.height <= 1)
    {
        return index_a;
    }

    auto index_b = m_nodes[index_a].child_index_1;
    auto index_c = m_nodes[index_a].child_index_2;
    auto &node_c = m_nodes[index_c];
    auto &node_b = m_nodes[index_b];

    auto root_node_height = m_nodes[m_root_ind].height;
    auto height_diff = node_c.height - node_b.height;
    if (height_diff > 1)
    { //! C is higher so it needs to move closer to root
        moveNodeUp(index_c);
        return index_c;
    }
    if (height_diff < -1)
    {
        moveNodeUp(index_b);
        return index_b;
    }
    return index_a;
}

//! \brief does a subtree rotation of subtree rooted at \p going_up_index  to reduce tree depth
//! \brief node C is put on As place, node A moves to Bs place and his new parent is C
//! \brief Cs children are thus A and higher node from C1 and C2 (has larger node.height)
//! \brief As children are thus B and lower node from C1 and C2 (has smaller node.height)
//! \brief Bs parent is A and his children stay the same
//! \brief     Example, old tree:
//! \brief
//! \brief           A
//! \brief       /       \
//! \brief      B         C
//! \brief    /   \     /   \  
//! \brief   B1   B2   C1   C2
//! \brief
//! \brief          assuming C2.height > C1.height, new tree is
//! \brief
//! \brief          C
//! \brief       /     \
//! \brief      A       C2
//! \brief     / \                                      
//! \brief    B   C1
//! \brief   / \      
//! \brief  B1  B2
void BoundingVolumeTree::moveNodeUp(int going_up_index)
{

    auto &node_c = m_nodes[going_up_index];
    auto index_a = node_c.parent_index;
    auto &node_a = m_nodes[index_a];

    bool switched = false;
    int index_b = node_a.child_index_1;
    if (node_a.child_index_1 == going_up_index) //! find which child of a is going_up
    {
        index_b = node_a.child_index_2;
        switched = true;
    }
    auto &node_b = m_nodes[index_b];

    auto index_c1 = node_c.child_index_1;
    auto index_c2 = node_c.child_index_2;

    auto &node_c1 = m_nodes[index_c1];
    auto &node_c2 = m_nodes[index_c2];

    node_c.parent_index = node_a.parent_index;
    node_a.parent_index = going_up_index;
    node_c.child_index_1 = index_a;

    if (node_c.parent_index != NULL_NODE) //! tell As old parent that he has a new kid
    {
        if (m_nodes[node_c.parent_index].child_index_1 == index_a)
        {
            m_nodes[node_c.parent_index].child_index_1 = going_up_index;
        }
        else
        {
            m_nodes[node_c.parent_index].child_index_2 = going_up_index;
        }
    }
    else
    { //! c is now root;
        m_root_ind = going_up_index;
    }

    if (node_c1.height > node_c2.height) //! c2 becomes child of A
    {
        node_c.child_index_2 = index_c1;
        node_c2.parent_index = index_a;
        if (!switched)
        {
            node_a.child_index_2 = index_c2;
        }
        else
        {
            node_a.child_index_1 = index_c2;
        }
        node_a.height = 1 + std::max(node_c2.height, node_b.height);
        node_c.height = 1 + std::max(node_c1.height, node_a.height);

        node_a.rect = makeUnion(node_b.rect, node_c2.rect);
        node_c.rect = makeUnion(node_a.rect, node_c1.rect);
    }
    else //! c1 becomes child of A
    {
        node_c.child_index_2 = index_c2;
        node_c1.parent_index = index_a;
        if (!switched)
        {
            node_a.child_index_2 = index_c1;
        }
        else
        {
            node_a.child_index_1 = index_c1;
        }

        node_a.height = 1 + std::max(node_c1.height, node_b.height);
        node_c.height = 1 + std::max(node_c2.height, node_a.height);

        node_a.rect = makeUnion(node_b.rect, node_c1.rect);
        node_c.rect = makeUnion(node_a.rect, node_c2.rect);
    }
}
//! \brief finds object indices that intersect a given \p rect
std::vector<int> BoundingVolumeTree::findIntersectingLeavesObject(int object_id) const
{
    assert(m_object2node_indices.contains(object_id));
    return findIntersectingLeaves(m_object2node_indices.get(object_id));
}

//! \brief finds object indices that intersect a given \p rect
std::vector<int> BoundingVolumeTree::findIntersectingLeaves(NodeId node_id) const
{
    std::vector<int> intersecting_leaves;
    if (m_object2node_indices.isEmpty()) //! if there are no objects there can be no intersections
    {
        return {};
    }

    const AABB rect = m_nodes.at(node_id).rect;

    static std::stack<NodeId> to_visit;
    auto &current_node = m_nodes.at(m_root_ind);
    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {
        auto current_index = to_visit.top();
        to_visit.pop();
        const auto &current_node = m_nodes[current_index];
        if (!intersects(rect, current_node.rect))
        {
            continue;
        }

        if (!current_node.isLeaf()) [[likely]]
        {
            to_visit.push(current_node.child_index_1);
            to_visit.push(current_node.child_index_2);
        }
        else if (current_index != node_id)
        {
            assert(current_node.object_index != NULL_NODE);
            assert(m_object2node_indices.get(current_node.object_index) == current_index);
            intersecting_leaves.push_back(current_node.object_index);
        }
    }

    return intersecting_leaves;
}

//! \brief finds object indices that intersect a given \p rect
std::vector<int> BoundingVolumeTree::findIntersectingLeaves(AABB rect) const
{
    std::vector<int> intersecting_leaves;
    if (m_object2node_indices.isEmpty()) //! if there are no objects there can be no intersections
    {
        return {};
    }

    std::stack<int> to_visit;
    auto &current_node = m_nodes.at(m_root_ind);
    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {
        auto current_index = to_visit.top();
        to_visit.pop();
        const auto &current_node = m_nodes.at(current_index);
        if (intersects(rect, current_node.rect))
        {

            if (current_node.child_index_1 != NULL_NODE)
            {
                to_visit.push(current_node.child_index_1);
            }
            if (current_node.child_index_2 != NULL_NODE)
            {
                to_visit.push(current_node.child_index_2);
            }

            if (current_node.isLeaf())
            {
                assert(current_node.object_index != NULL_NODE);
                assert(m_object2node_indices.get(current_node.object_index) == current_index);
                intersecting_leaves.push_back(current_node.object_index);
            }
        }
    }

    return intersecting_leaves;
}

std::vector<BoundingVolumeTree::NodeId> BoundingVolumeTree::findIntersectingLeaveNodes(AABB rect) const
{
    std::vector<NodeId> intersecting_leaves;
    if (m_object2node_indices.isEmpty()) //! if there are no objects there can be no intersections
    {
        return {};
    }

    std::stack<NodeId> to_visit;
    auto &current_node = m_nodes.at(m_root_ind);
    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {
        auto current_index = to_visit.top();
        to_visit.pop();
        const auto &current_node = m_nodes.at(current_index);
        if (intersects(rect, current_node.rect))
        {

            if (current_node.child_index_1 != NULL_NODE)
            {
                to_visit.push(current_node.child_index_1);
            }
            if (current_node.child_index_2 != NULL_NODE)
            {
                to_visit.push(current_node.child_index_2);
            }

            if (current_node.isLeaf())
            {
                assert(current_node.object_index != NULL_NODE);
                assert(m_object2node_indices.get(current_node.object_index) == current_index);
                intersecting_leaves.push_back(current_index);
            }
        }
    }

    return intersecting_leaves;
}

int BoundingVolumeTree::calcMaxDepth() const
{
    std::queue<std::pair<int, int>> to_visit;
    to_visit.push({m_root_ind, 0});
    int max_lvl = 0;
    while (!to_visit.empty())
    {

        auto current_index = to_visit.front().first;
        auto lvl = to_visit.front().second;
        to_visit.pop();
        if (lvl > max_lvl)
        {
            max_lvl = lvl;
        }
        auto &current = m_nodes.at(current_index);
        if (!current.isLeaf())
        {
            auto &child1 = m_nodes.at(current.child_index_1);
            auto &child2 = m_nodes.at(current.child_index_2);
            to_visit.push({current.child_index_1, lvl + 1});
            to_visit.push({current.child_index_2, lvl + 1});
        }
    }
    assert(max_lvl == m_nodes.at(m_root_ind).height);
    return max_lvl;
}

//! \brief finds if segment intersects given rectangle
//! \param from starting point of the segment
//! \param to end point of the segment
//! \param rect
//! \returns true if there is an intersection
bool BoundingVolumeTree::intersectsLine(utils::Vector2f from, utils::Vector2f to, AABB rect)
{
    auto dr = to - from;

    utils::Vector2f normal = {dr.y, -dr.x};
    normal /= norm(normal);

    utils::Vector2f r1 = rect.r_min;
    utils::Vector2f r2 = rect.r_min + utils::Vector2f{rect.r_max.x - rect.r_min.x, 0};
    utils::Vector2f r3 = rect.r_max;
    utils::Vector2f r4 = rect.r_min + utils::Vector2f{0, rect.r_max.y - rect.r_min.y};

    auto proj = projectOnAxis(normal, {r1, r2, r3, r4});
    auto proj2 = projectOnAxis(normal, {from});
    return overlap1D(proj, proj2);
}

//! \brief finds objects whose bounding rects intersect given a segment
//! \param from starting point of the segment
//! \param dir direction vector of the line
//! \param length of the segment
//! \returns list of object indices
std::vector<int> BoundingVolumeTree::rayCast(utils::Vector2f from, utils::Vector2f dir, float length)
{

    if (isEmpty()) //! empty trees have nothing
    {
        return {};
    }

    utils::Vector2f to = from + dir * length;
    std::vector<int> intersections;

    std::queue<int> to_visit;
    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {

        int current_ind = to_visit.front();
        to_visit.pop();
        auto &current = m_nodes.at(current_ind);

        if (intersectsLine(from, to, current.rect))
        {
            if (!current.isLeaf())
            {
                to_visit.push(current.child_index_1);
                to_visit.push(current.child_index_2);
            }
            else
            {
                intersections.push_back(current.object_index);
            }
        }
    }

    return intersections;
}

void BoundingVolumeTree::clear()
{
    m_object2node_indices.clear();
    m_root_ind = NULL_NODE;
    m_free_list_head = NULL_NODE;
    m_nodes_count = 0;
}

int BoundingVolumeTree::maxBalanceFactor() const
{
    int max_balance = 0;
    std::queue<int> to_visit;

    to_visit.push(m_root_ind);
    while (!to_visit.empty())
    {
        auto &node = m_nodes.at(to_visit.front());
        to_visit.pop();
        if (!node.isLeaf())
        {
            auto h1 = m_nodes.at(node.child_index_1).height;
            auto h2 = m_nodes.at(node.child_index_2).height;
            max_balance = std::max(max_balance, std::abs(h1 - h2));
            to_visit.push(node.child_index_1);
            to_visit.push(node.child_index_2);
        }
    }
    return max_balance;
}

//! \brief finds intersectings bounding rectangles accross this and \p tree
//! \returns list of object indices whose bounding rects intersect
std::vector<std::pair<int, int>> BoundingVolumeTree::findClosePairsWith(BoundingVolumeTree &tree) const
{
    std::vector<std::pair<int, int>> close_pairs;

    const std::vector<NodeId> &node_ids = m_object2node_indices.data;
    for (NodeId node_ind : node_ids)
    {
        int object_ind = m_nodes.at(node_ind).object_index;

        auto nearest_objects_inds = tree.findIntersectingLeaves(m_nodes.at(node_ind).rect);
        for (auto i : nearest_objects_inds)
        {
            if (i == object_ind)
            {
                continue;
            }
            close_pairs.push_back({object_ind, i});
        }
    }
    return close_pairs;
}
const std::vector<std::pair<int, int>> &BoundingVolumeTree::findClosePairsWithin(AABB bounds)
{
    m_close_pairs.clear();
    if (isEmpty() || m_nodes.at(m_root_ind).isLeaf())
    {
        return m_close_pairs;
    }

    std::vector<NodeId> candidate_nodes = findIntersectingLeaveNodes(bounds);
    std::unordered_set<unsigned long long> visited;
    for (NodeId node_id : candidate_nodes)
    {
        const BVHNode &node = m_nodes.at(node_id);

        std::vector<int> intersecting_objects = findIntersectingLeaves(node_id);
        for (int neighbour_obj_id : intersecting_objects)
        {
            std::pair<int, int> close_pair = {std::min(node.object_index, neighbour_obj_id), std::max(node.object_index, neighbour_obj_id)};
            unsigned long long pair_id = (unsigned long long)close_pair.first + ((unsigned long long)(close_pair.second) << 32);
            if (!visited.contains(pair_id))
            {
                m_close_pairs.push_back(close_pair);
                visited.insert(pair_id);
            }
        }
    }
    return m_close_pairs;
}

template <class DataType>
class SafeVector
{

public:
    SafeVector(std::vector<DataType> &data)
        : m_data(data)
    {
    }
    void clear(std::size_t max_size)
    {
        m_max_size = max_size;
        m_data.resize(max_size);
        m_count = 0;
    }

    std::size_t size() const
    {
        return m_count;
    }

    bool insertSafe(const DataType &datum)
    {
        if (m_count >= m_max_size)
        {
            return false;
        }
        int index = m_count.fetch_add(1);
        m_data[index] = datum;

        return true;
    }

    const std::vector<DataType> &getData()
    {
        m_data.resize(m_count);
        return m_data;
    }

private:
    std::size_t m_max_size = 0;
    std::atomic<std::size_t> m_count = 0;
    std::vector<DataType> &m_data;
};

const std::vector<std::pair<int, int>> &BoundingVolumeTree::findClosePairsWithin()
{
    m_close_pairs.clear();

    if (isEmpty() || m_nodes.at(m_root_ind).isLeaf())
    {
        return m_close_pairs;
    }

    const std::vector<NodeId> &node_ids = m_object2node_indices.data;
// #define COLLISIONS_THREAD_COUNT 6
#ifdef COLLISIONS_THREAD_COUNT

    auto check_one = [this](NodeId node_id,
                            std::stack<NodeId> &to_visit,
                            std::vector<std::pair<int, int>> &result)
    {
        BVHNode &current_node = m_nodes[node_id];
        int obj_id = current_node.object_index;
        const AABB rect = current_node.rect;

        to_visit.push(m_root_ind);
        while (!to_visit.empty())
        {
            auto current_index = to_visit.top();
            to_visit.pop();
            const auto &current_node = m_nodes[current_index];
            if (!intersects(rect, current_node.rect))
            {
                continue;
            }

            if (!current_node.isLeaf()) [[likely]]
            {
                to_visit.push(current_node.child_index_1);
                to_visit.push(current_node.child_index_2);
            }
            else if (current_index != node_id)
            {
                result.emplace_back(obj_id, current_node.object_index);
            }
        }
    };

    struct Job
    {
        std::stack<NodeId> to_visit;
        std::vector<std::pair<int, int>> result;
        std::thread worker;
    };
    static std::array<Job, COLLISIONS_THREAD_COUNT> thread_pool;

    std::atomic<int> next_node_id{0};

    for (std::size_t i = 0; i < thread_pool.size(); ++i)
    {
        auto job = [&, i]()
        {
            std::stack<NodeId> &to_visit = thread_pool.at(i).to_visit;
            thread_pool.at(i).result.clear();

            while (true)
            {
                std::size_t idx = next_node_id.fetch_add(1, std::memory_order_relaxed);

                if (idx >= node_ids.size())
                {
                    break;
                }

                check_one(node_ids[idx], to_visit, thread_pool.at(i).result);
            }
        };
        thread_pool.at(i).worker = std::thread{job};
    }
    for (std::size_t i = 0; i < thread_pool.size(); ++i)
    {
        thread_pool.at(i).worker.join();
    }
    for (Job &job : thread_pool)
    {
        m_close_pairs.insert(m_close_pairs.end(), job.result.begin(), job.result.end());
    }
    return m_close_pairs;
#else

    static std::stack<NodeId> to_visit;
    for (NodeId node_id : node_ids)
    {
        BVHNode &current_node = m_nodes[node_id];
        int obj_id = current_node.object_index;
        const AABB rect = current_node.rect;

        to_visit.push(m_root_ind);
        while (!to_visit.empty())
        {
            auto current_index = to_visit.top();
            to_visit.pop();
            const auto &current_node = m_nodes[current_index];
            if (!intersects(rect, current_node.rect))
            {
                continue;
            }

            if (!current_node.isLeaf()) [[likely]]
            {
                to_visit.push(current_node.child_index_1);
                to_visit.push(current_node.child_index_2);
            }
            else if (current_index != node_id)
            {
                assert(current_node.object_index != NULL_NODE);
                assert(m_object2node_indices.get(current_node.object_index) == current_index);

                //! prevent getting pairs twice
                if (obj_id > current_node.object_index)
                {
                    m_close_pairs.emplace_back(obj_id, current_node.object_index);
                }
            }
        }
    }
    return m_close_pairs;
#endif

    //! this code is slower for some reason?
    /* NodeId root_ind = m_root_ind;
    BVHNode root = m_nodes.at(root_ind);
    static std::vector<std::pair<int, int>> to_visit;
    to_visit.emplace_back(root_ind, root_ind);
    while (!to_visit.empty())
    {
        auto [node_ind_i, node_ind_j] = to_visit.back();
        to_visit.pop_back();

        const auto &node_i = m_nodes[node_ind_i];
        const auto &node_j = m_nodes[node_ind_j];

        bool nodes_intersect = intersects(node_i.rect, node_j.rect);
        if (!nodes_intersect)
        {
            continue;
        }
        if (node_i.isLeaf() && node_j.isLeaf())
        {
            m_close_pairs.push_back({node_i.object_index, node_j.object_index});
        }
        else if (!node_i.isLeaf() && node_j.isLeaf())
        {
            to_visit.emplace_back(node_i.child_index_1, node_ind_j);
            to_visit.emplace_back(node_i.child_index_2, node_ind_j);
        }
        else if (node_i.isLeaf() && !node_j.isLeaf())
        {
            to_visit.emplace_back(node_ind_i, node_j.child_index_1);
            to_visit.emplace_back(node_ind_i, node_j.child_index_2);
        }
        else [[likely]]
        {
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_2);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_2);
        }
    } */
}

//! \brief finds intersectings bounding rectangles accross this and \p tree
//! \returns list of object indices whose bounding rects intersect
std::vector<std::pair<int, int>> BoundingVolumeTree::findClosePairsWith2(BoundingVolumeTree &tree)
{
    m_close_pairs.clear();

    //! one of the trees is empty
    if (isEmpty() || tree.isEmpty())
    {
        return {};
    }

    std::vector<std::pair<int, int>> to_visit = {{m_root_ind, tree.m_root_ind}};
    to_visit.reserve(std::max(tree.m_nodes.size(), m_nodes.size()));

    while (!to_visit.empty())
    {
        auto [node_ind_i, node_ind_j] = to_visit.back();
        to_visit.pop_back();

        const auto &node_i = m_nodes[node_ind_i];
        const auto &node_j = tree.m_nodes[node_ind_j];

        if (!intersects(node_i.rect, node_j.rect))
        {
            continue;
        }
        if (!node_i.isLeaf() && !node_j.isLeaf()) [[likely]]
        {
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_2);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_2);
        }
        else if (!node_i.isLeaf() && node_j.isLeaf())
        {
            to_visit.emplace_back(node_i.child_index_1, node_ind_j);
            to_visit.emplace_back(node_i.child_index_2, node_ind_j);
        }
        else if (node_i.isLeaf() && !node_j.isLeaf())
        {
            to_visit.emplace_back(node_ind_i, node_j.child_index_1);
            to_visit.emplace_back(node_ind_i, node_j.child_index_2);
        }
        else
        {
            m_close_pairs.emplace_back(node_i.object_index, node_j.object_index);
        }
    }

    return m_close_pairs;
}

std::vector<std::pair<int, int>> BoundingVolumeTree::findClosePairsWith2(BoundingVolumeTree &tree, AABB bounds)
{
    m_close_pairs.clear();

    //! one of the trees is empty
    if (isEmpty() || tree.isEmpty())
    {
        return {};
    }
    std::size_t obj_count = getObjectsCount();
    std::size_t obj_count_other = tree.getObjectsCount();
    std::vector<NodeId> candidate_nodes = findIntersectingLeaveNodes(bounds);
    for (NodeId node_id : candidate_nodes)
    {
        const BVHNode &node = m_nodes.at(node_id);

        std::vector<int> intersecting_objects = tree.findIntersectingLeaves(node.rect);
        for (int neighbour_obj_id : intersecting_objects)
        {
            std::pair<int, int> close_pair = {std::min(node.object_index, neighbour_obj_id), std::max(node.object_index, neighbour_obj_id)};
            m_close_pairs.push_back(close_pair);
        }
    }
    return m_close_pairs;

    std::vector<std::pair<int, int>> close_pairs;
    std::vector<std::pair<int, int>> to_visit = {{m_root_ind, tree.m_root_ind}};
    to_visit.reserve(std::max(tree.m_nodes.size(), m_nodes.size()));

    while (!to_visit.empty())
    {
        auto [node_ind_i, node_ind_j] = to_visit.back();
        to_visit.pop_back();

        const auto &node_i = m_nodes.at(node_ind_i);
        const auto &node_j = tree.m_nodes.at(node_ind_j);

        if (!intersects(node_i.rect, node_j.rect))
        {
            continue;
        }
        if (!node_i.isLeaf() && !node_j.isLeaf())
        {
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_1, node_j.child_index_2);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_1);
            to_visit.emplace_back(node_i.child_index_2, node_j.child_index_2);
        }
        if (!node_i.isLeaf() && node_j.isLeaf())
        {
            to_visit.emplace_back(node_i.child_index_1, node_ind_j);
            to_visit.emplace_back(node_i.child_index_2, node_ind_j);
        }
        if (node_i.isLeaf() && !node_j.isLeaf())
        {
            to_visit.emplace_back(node_ind_i, node_j.child_index_1);
            to_visit.emplace_back(node_ind_i, node_j.child_index_2);
        }
        if (node_i.isLeaf() && node_j.isLeaf())
        {
            close_pairs.push_back({node_i.object_index, node_j.object_index});
        }
    }

    return close_pairs;
}

const std::size_t BoundingVolumeTree::getObjectsCount() const
{
    return m_object2node_indices.size();
}

const AABB &BoundingVolumeTree::getObjectRect(int object_ind) const
{
    return m_nodes.at(m_object2node_indices.get(object_ind)).rect;
}

BoundingVolumeTree::NodeId BoundingVolumeTree::getFreeNode()
{
    NodeId node_id = m_nodes_count;
    if (m_free_list_head != NULL_NODE)
    {
        node_id = m_free_list_head;
        m_free_list_head = m_nodes.at(m_free_list_head).parent_index;
    }

    if (node_id >= m_nodes.size())
    {
        m_nodes.resize(m_nodes.size() * 2);
    }
    m_nodes_count++;
    return node_id;
}

void BoundingVolumeTree::addNodeToFreeList(BoundingVolumeTree::NodeId node_id)
{
    assert(m_nodes_count > 0);

    m_nodes.at(node_id).parent_index = m_free_list_head;
    m_free_list_head = node_id;
    m_nodes_count--;
}
bool BoundingVolumeTree::isEmpty() const
{
    return m_root_ind == NULL_NODE;
}

void BoundingVolumeTree::applyOffset(utils::Vector2f offset)
{
    for (BVHNode &node : m_nodes)
    {
        node.rect.r_min += offset;
        node.rect.r_max += offset;
    }
}