#pragma once

#include <unordered_map>
#include <vector>
#include <string>
#include <cstdint>
#include <limits>

#include <TimerQuery.h>

#include "Statistics.h"

using TimingsNodeId = uint32_t;
constexpr auto NULL_TIMING = std::numeric_limits<TimingsNodeId>::max();
struct TimingsNode
{
    TimingsNodeId parent;
    std::vector<TimingsNodeId> children;
    std::string name;
    Statistics stats;
    TimerQuery query;
    std::size_t max_value_frame_id = 0;
};
struct TimingsTree
{
private:
    using LeafNodeId = uint32_t;

public:
    TimingsTree()
    {
        m_nodes.resize(1);
        m_name_node_ids["App"] = 0;
        m_root_id = 0;
    }
    TimingsNodeId insert(TimingsNodeId parent, const std::string &name)
    {
        TimingsNode new_node;
        new_node.parent = parent;
        new_node.name = name;
        TimingsNodeId new_node_id = m_nodes.size();
        m_nodes.emplace_back(std::move(new_node));

        m_nodes.at(parent).children.push_back(new_node_id);
        m_name_node_ids[name] = new_node_id;

        return new_node_id;
    }

    void initQueries()
    {
        //! construct a vector of leaf nodes, which containt the OpenGL queries
        if (m_root_id == NULL_TIMING)
        {
            return;
        }

        m_leaf_node_ids.clear();

        std::vector<TimingsNodeId> to_visit = {m_root_id};
        while (!to_visit.empty())
        {
            TimingsNodeId curr_id = to_visit.back();
            to_visit.pop_back();

            //! init queries for leaf nodes
            if (isLeaf(curr_id))
            {
                m_nodes.at(curr_id).query.init();
                m_leaf_node_ids.push_back(curr_id);
            }

            for (TimingsNodeId child_id : m_nodes.at(curr_id).children)
            {
                to_visit.push_back(child_id);
            }
        }
    }

    void begin(const std::string &timing_name)
    {
        TimingsNodeId node_id = m_name_node_ids.at(timing_name);
        if (!isLeaf(node_id))
        {
            return;
        }
        m_nodes.at(node_id).query.begin();
    }

    bool isLeaf(TimingsNodeId node_id) const
    {
        return m_nodes.at(node_id).children.empty();
    }
    void end(const std::string &timing_name)
    {
        TimingsNodeId node_id = m_name_node_ids.at(timing_name);
        if (!isLeaf(node_id))
        {
            return;
        }
        m_nodes.at(node_id).query.end();
    }

    void updateTimings()
    {
        propagateTimings(m_root_id);
    }

    template <class Fn, class Fn2>
    void dfs(TimingsNodeId curr_id, Fn callback, Fn2 callback_after)
    {
        if(!callback(m_nodes.at(curr_id)))
        {
            return;
        }

        for (TimingsNodeId child_id : m_nodes.at(curr_id).children)
        {
            dfs(child_id, callback, callback_after);
        }

        callback_after(m_nodes.at(curr_id));
    }
    template <class Fn, class Fn2>
    void walkTree(Fn callback, Fn2 callback_after)
    {
        dfs(m_root_id, callback, callback_after);
    }
    double propagateTimings(TimingsNodeId curr_id)
    {
        //! if node is a leaf, we query the result, otherwise get the result from subtree via dfs
        Statistics &stats = m_nodes.at(curr_id).stats;

        if (isLeaf(curr_id))
        {
            TimerQuery &query = m_nodes.at(curr_id).query;
            double result = 0.;
            if (query.queryResult(result))
            {
                if (result > stats.getMax())
                {
                    m_nodes.at(curr_id).max_value_frame_id = m_current_frame_id;
                }
                stats.addNumber(result);
            }
            return result;
        }

        double subtree_sum = 0.f;
        for (TimingsNodeId child_id : m_nodes.at(curr_id).children)
        {
            subtree_sum += propagateTimings(child_id);
        }

        stats.addNumber(subtree_sum);
        return subtree_sum;
    }

    void clear()
    {
        m_nodes.clear();
        m_leaf_node_ids.clear();
        m_name_node_ids.clear();
        m_root_id = NULL_TIMING;
    }

private:
    std::size_t m_current_frame_id = 0;
    std::size_t m_timings_report_frame_period = 180;
    std::unordered_map<std::string, TimingsNodeId> m_name_node_ids;
    std::vector<TimingsNodeId> m_leaf_node_ids;
    std::vector<TimingsNode> m_nodes;
    TimingsNodeId m_root_id = NULL_TIMING;
};

struct TimingsBlock
{
    TimingsBlock(TimingsTree &tree, const std::string &name)
        : m_tree_ref(tree),
          m_name(name)
    {
        m_tree_ref.begin(m_name);
    }
    ~TimingsBlock()
    {
        m_tree_ref.end(m_name);
    }

    TimingsBlock(const TimingsBlock &) = delete;
    TimingsBlock &operator=(const TimingsBlock &) = delete;
    TimingsBlock(TimingsBlock &&) = delete;
    TimingsBlock &operator=(TimingsBlock &&) = delete;

private:
    TimingsTree &m_tree_ref;
    std::string m_name;
};

extern TimingsTree g_timings;