struct Missing;
struct Root {};
struct Virtual : virtual Root { Missing m; ~Virtual(){} };
