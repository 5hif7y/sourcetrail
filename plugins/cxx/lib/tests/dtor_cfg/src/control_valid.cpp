// Control: valid code still records the implicit member destructor calls.
struct Item { ~Item(){} };
struct Holder { Item item; ~Holder(){} };
template <typename T> struct Box { T value; ~Box(){} };
template <typename T> struct Later { T value; ~Later(){} };
void use()
{
	Box<Item> box;
}
