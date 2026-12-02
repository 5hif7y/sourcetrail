template <typename T> struct Box { T value; ~Box(){} };
struct Missing;
void destroy(Box<Missing>* box)
{
	delete box;
}
