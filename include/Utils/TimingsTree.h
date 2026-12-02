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
    bool measured = false; // true if a TimingsBlock was ever used for this node
};
struct TimingsTree
{
private:
    using LeafNodeId = uint32_t;

public:
    TimingsTree()
    {
        clear();
    }

    TimingsNodeId insert(TimingsNodeId parent, const std::string &name)
    {
        TimingsNode new_node;
        new_node.parent = parent;
        new_node.name = name;
        new_node.stats = Statistics{m_timings_report_frame_period};
        TimingsNodeId new_node_id = m_nodes.size();
        m_nodes.emplace_back(std::move(new_node));
        m_nodes.back().query.init();

        m_nodes.at(parent).children.push_back(new_node_id);
        m_name_node_ids[name] = new_node_id;

        return new_node_id;
    }

    bool isLeaf(TimingsNodeId node_id) const
    {
        return m_nodes.at(node_id).children.empty();
    }

    void updateTimings()
    {
        propagateTimings(m_root_id);
    }

    template <class Fn, class Fn2>
    void dfs(TimingsNodeId curr_id, Fn callback, Fn2 callback_after)
    {
        if (!callback(m_nodes.at(curr_id)))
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
    
    void init()
    {
        if (m_root_id == NULL_TIMING)
        {
            return;
        }

        m_nodes[m_root_id].query.init();
    }

    void initQueries()
    {
        if (m_root_id == NULL_TIMING)
        {
            return;
        }

        for (TimingsNodeId id = 0; id < m_nodes.size(); ++id)
        {
            m_nodes[id].query.init();
        }
    }

    void begin(const std::string &timing_name)
    {
        if (!m_name_node_ids.contains(timing_name))
        {
            //! it does not exist yet -> do initialization
            TimingsNodeId parent_id = m_running_queries_stack.back();
            insert(parent_id, timing_name);
        }
            
        TimingsNodeId node_id = m_name_node_ids.at(timing_name);
        TimingsNode &node = m_nodes.at(node_id);
        node.measured = true;
        node.query.begin();
        m_running_queries_stack.push_back(node_id);
    }

    void end(const std::string &timing_name)
    {
        m_nodes.at(m_name_node_ids.at(timing_name)).query.end();
        m_running_queries_stack.pop_back();
    }

    void clear()
    {
        m_name_node_ids.clear();
        m_nodes.resize(1);
        m_name_node_ids["App"] = 0;
        m_nodes.back().name = "App";
        m_root_id = 0;
        m_running_queries_stack.push_back(m_root_id);
    }

private:
    double propagateTimings(TimingsNodeId curr_id)
    {
        // always recurse so children get their stats updated and their query rings advanced
        double subtree_sum = 0.;
        for (TimingsNodeId child_id : m_nodes.at(curr_id).children)
        {
            subtree_sum += propagateTimings(child_id);
        }

        TimingsNode &node = m_nodes.at(curr_id);
        Statistics &stats = node.stats;

        if (node.measured)
        {
            double result = 0.;
            if (node.query.queryResult(result))
            {
                if (result > stats.getMax())
                {
                    node.max_value_frame_id = m_current_frame_id;
                }
                stats.addNumber(result);
            }
            return result;
        }

        // no block measured this node: fall back to sum of children
        stats.addNumber(subtree_sum);
        return subtree_sum;
    }

private:
    std::size_t m_current_frame_id = 0;
    std::size_t m_timings_report_frame_period = 120;
    std::unordered_map<std::string, TimingsNodeId> m_name_node_ids;
    std::vector<TimingsNodeId> m_leaf_node_ids;
    std::vector<TimingsNode> m_nodes;
    TimingsNodeId m_root_id = NULL_TIMING;

    std::vector<TimingsNodeId> m_running_queries_stack;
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