class tm19: text {
  classprocedures:
    InitializeClass() returns boolean;
    InitializeObject(struct tm19 *self) returns boolean;
    FinalizeObject(struct tm19 *self);
  overrides:
    ViewName() returns char *;
};
