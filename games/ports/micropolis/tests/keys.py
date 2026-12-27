"""Button scripts for the tests. K() collects moves as "frame buttons" text."""
class K:
    def __init__(s, t=10): s.t = t; s.out = []
    def tap(s, b, gap=6): s.out.append("%d %s" % (s.t, b)); s.t += gap; return s
    def go(s, dx, dy, hold=""):
        for b, n in (("right" if dx > 0 else "left", abs(dx)), ("down" if dy > 0 else "up", abs(dy))):
            for _ in range(n): s.out.append("%d %s" % (s.t, b + ("+" + hold if hold else ""))); s.t += 1; hold and s.out.append("%d %s" % (s.t, hold)); s.t += 1
        return s
    def line(s, dx, dy): s.out.append("%d a" % s.t); s.t += 1; s.go(dx, dy, "a"); s.t += 3; return s
    def wait(s, n): s.t += n; return s
    TOOLS = "road rail wire doze home shop works park coal atom police fire stadium port plane look".split()
    now = "home"
    def tool(s, name, advised=None):
        a = s.TOOLS.index(advised or s.now); b = s.TOOLS.index(name); s.tap("b")
        if a // 8 != b // 8: s.tap("down")
        d = b % 8 - a % 8
        for _ in range(abs(d)): s.tap("right" if d > 0 else "left", 4)
        s.tap("a"); s.now = name; return s
    def __str__(s): return "; ".join(s.out)
def start(k):
    return k.wait(50).tap("a").wait(170).tap("a").wait(20)
def town(k):
    k.tap("a").go(3, 0).tap("a").go(3, 0).tap("a").go(-8, 2)
    k.tool("road", "road").line(14, 0)
    k.tool("coal", "coal").go(-4, 2).tap("a").wait(12)
    k.tool("wire", "wire").go(0, -2).line(0, -2)
    k.tool("works", "works").go(-3, 4).tap("a").go(-3, 0).tap("a").go(-3, 0)
    k.tool("shop", "shop").tap("a").wait(10)
    return k
def second_street(k):
    k.wait(12).tool("road").go(-1, -2).line(0, -4).line(13, 0).wait(12)
    k.tool("wire").go(-3, 1).line(0, -2).wait(12)
    k.tool("home").go(-2, -1).tap("a").go(-3, 0).tap("a").go(-3, 0).tap("a").wait(12)
    k.tool("shop").go(10, 0).tap("a").wait(12).tool("works").go(0, 4).tap("a").wait(12)
    return k.tool("fire").go(3, 0).tap("a").wait(12)
