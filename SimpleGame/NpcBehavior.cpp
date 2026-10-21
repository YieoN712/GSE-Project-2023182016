#include "stdafx.h"
#include "NpcBehavior.h"
#include <vector>

namespace
{
    using Activity = NpcBehavior::Activity;
    using Plan = NpcBehavior::Plan;
    enum class Kind
    {
        Selector,
        Sequence,
        Time,
        Action
    };

    struct Node
    {
        Kind kind;
        float begin = 0, end = 24;
        Plan plan;
        std::vector<Node> children;

        bool Tick(float hour, Plan& result) const
        {
            if (kind == Kind::Time)
                return hour >= begin && hour < end;
            if (kind == Kind::Action)
            {
                result = plan;
                return true;
            }
            for (const auto& child : children)
            {
                bool success = child.Tick(hour, result);
                if (kind == Kind::Selector && success)
                    return true;
                if (kind == Kind::Sequence && !success)
                    return false;
            }
            return kind == Kind::Sequence;
        }
    };

    Node action(Vec3 p, Activity a, bool inside = false)
    {
        Node n;
        n.kind = Kind::Action;
        n.plan = {p, a, inside};
        return n;
    }

    Node during(float start, float end, Node leaf)
    {
        Node condition;
        condition.kind = Kind::Time;
        condition.begin = start;
        condition.end = end;
        Node sequence;
        sequence.kind = Kind::Sequence;
        sequence.children = {condition, leaf};
        return sequence;
    }

    Node selector(std::initializer_list<Node> children)
    {
        Node n;
        n.kind = Kind::Selector;
        n.children = children;
        return n;
    }
}

NpcBehavior::Plan NpcBehavior::Evaluate(CharacterRole role, float hour, bool finished, int riaPhase)
{
    // Each interactive role owns a priority selector of conditional action sequences.
    // Movement is executed by Game; rendering and persistence are not owned by the tree.
    static const Node herbalist =
        selector({during(4, 7, action(Vec3(-62, 0, -52), Activity::Gather)),
            during(7, 12, action(Vec3(-22, 0, 12), Activity::Sell)),
            during(12, 18, action(Vec3(-36, 0, 33), Activity::Rest)),
            action(Vec3(-36, 0, 33), Activity::Rest)});
    static const Node keeper = selector({during(7, 12, action(Vec3(-14, 0, 9), Activity::Repair)),
        during(12, 14, action(Vec3(-5, 0, -1), Activity::Rest)),
        during(14, 19, action(Vec3(-14, 0, 9), Activity::Repair)),
        action(Vec3(-14, 0, 9), Activity::Rest, true)});
    static const Node merchant = selector({during(4, 7, action(Vec3(22, 0, 7), Activity::Repair)),
        during(7, 16, action(Vec3(14, 0, 11), Activity::Sell)),
        during(16, 19, action(Vec3(22, 0, 7), Activity::Ledger)),
        action(Vec3(22, 0, 7), Activity::Rest)});
    static const Node banker = selector({during(8, 17, action(Vec3(-24, 0, -8), Activity::Ledger)),
        during(17, 19, action(Vec3(-5, 0, -1), Activity::Rest)),
        action(Vec3(-24, 0, 34), Activity::Rest)});
    static const Node guard = selector({during(4, 10, action(Vec3(-4, 0, -68), Activity::Patrol)),
        during(10, 12, action(Vec3(-14, 0, -53), Activity::Rest)),
        during(12, 20, action(Vec3(68, 0, -4), Activity::Patrol)),
        action(Vec3(-14, 0, -53), Activity::Patrol)});
    static const Node ria = selector({action(Vec3(-3, 0, 1), Activity::Wait)});
    if (role == CharacterRole::Keeper && !finished)
        return {Vec3(-14, 0, 9), Activity::Rest, true};
    // Ria's introduction/travel is a higher-priority story branch; never schedule her away from reporting.
    if (role == CharacterRole::Ria && riaPhase != 2)
        return {Vec3(-3, 0, 1), Activity::Wait, false};
    const Node* tree = role == CharacterRole::Herbalist  ? &herbalist
                       : role == CharacterRole::Keeper   ? &keeper
                       : role == CharacterRole::Guard    ? &guard
                       : role == CharacterRole::Merchant ? &merchant
                       : role == CharacterRole::Banker   ? &banker
                                                         : &ria;
    Plan result;
    tree->Tick(hour, result);
    return result;
}

const wchar_t* NpcBehavior::Label(Activity a)
{
    switch (a)
    {
    case Activity::Teach:
        return L"조작 안내";
    case Activity::Repair:
        return L"작업 중";
    case Activity::Gather:
        return L"약초 채집 중";
    case Activity::Sell:
        return L"판매 중";
    case Activity::Patrol:
        return L"순찰 중";
    case Activity::Ledger:
        return L"장부 정리 중";
    case Activity::Rest:
        return L"쉬는 중";
    default:
        return L"광장 대기";
    }
}
