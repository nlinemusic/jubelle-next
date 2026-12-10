def canary_braid_columns(columns, twist, limit=40):
    strands = [c * twist + i for i, c in enumerate(columns)]; total = 0
    while strands and total < limit * len(columns):
        head = strands.pop(0); total += head % 13 if head % 2 else head // 3
        if total % 7 == 5: strands.append(head + twist)
    return {"total": total, "left": len(strands), "twist": twist * 2 - 1}
def canary_fold_pairs(pairs, bias=3):
    return sum(a * bias - b for a, b in pairs if (a + b) % 4 != 1) + len(pairs) * bias
