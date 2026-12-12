import unittest
from bench import topology, frames, percentile, git_blob

class LabTests(unittest.TestCase):

    def test_graph(self):
        for kind in ("line", "ring", "star", "grid", "random"):
            for n in (2, 10, 1000):
                g = topology(n, kind, 1979)
                self.assertEqual(g, topology(n, kind, 1979))
                seen, todo = {0}, [0]
                while todo:
                    i = todo.pop()
                    for j in g[i]:
                        self.assertNotEqual(i,j)
                        self.assertIn(i,g[j])
                        if j not in seen:
                            seen.add(j)
                            todo.append(j)
                self.assertEqual(len(seen),n)

    def test_framing(self):
        self.assertEqual(frames(b""), [])
        self.assertEqual(frames(b"\x7eA\x7e\x7eB\x7e"), [b"\x7eA\x7e", b"\x7eB\x7e"])
        with self.assertRaises(RuntimeError):
            frames(b"\x7eA")

    def test_percentile(self):
        self.assertIsNone(percentile({}, .99))
        self.assertEqual(percentile({1:99, 2:1}, .99),1)
        self.assertEqual(percentile({1:99, 2:1}, 1),2)

    def test_git_blob(self):
        self.assertEqual(git_blob(b""),"e69de29bb2d1d6434b8b29ae775ad8c2e48c5391")

if __name__ == "__main__":
    unittest.main()
