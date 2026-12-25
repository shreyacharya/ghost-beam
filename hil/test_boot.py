"""Task 1: each role boots and announces itself within 5 s of a reset."""


def test_node_a_boots(node_a):
    node_a.reset()
    node_a.expect(r"node-a up", timeout=5)


def test_node_b_boots(node_b):
    node_b.reset()
    node_b.expect(r"node-b up", timeout=5)
