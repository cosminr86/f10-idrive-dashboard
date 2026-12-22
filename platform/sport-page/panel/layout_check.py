# SPDX-License-Identifier: GPL-3.0-only
# for the panels' tests: every image has its own size and a place on the panel in the full or the split layout
import split_screen


def position(node, key, layout):
    prop = next(p for p in node.iter("property") if p.get("id") == key)
    values = {a.get("conditionValue"): a.get("value") for a in prop.iter("assignment")}
    assert not values or set(values) == {"0", "1", "2"} and values["0"] == values["2"] == prop.get("value")
    return int(values.get(layout, prop.get("value")))


# returns the models shown beside the split screen
def check_places(tree, models, images):
    left, beside = dict(models), set()
    for node in tree.findall(".//image"):
        model = int(node.get("model"))
        w, h = images[left.pop(model)].size
        size = {p.get("id"): p.get("value") for p in node.iter("property")}
        assert (str(w), str(h)) == (size["9"], size["10"])
        shown = []
        for layout, width in (("0", 1024), ("1", split_screen.WIDTH)):
            x, y = position(node, "20", layout), position(node, "21", layout)
            shown.append(x != split_screen.HIDDEN)
            assert 8 <= y <= 382 - h and (not shown[-1] or 4 <= x <= width + 4 - w), (model, layout)
        assert any(shown), model
        if shown[1]:
            beside.add(model)
    assert not left
    return beside
