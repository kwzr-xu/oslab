int gcd(int a, int b) { return b ? gcd(b, a % b) : a; }

int eval_0() {return (gcd(256, 144)
);}
